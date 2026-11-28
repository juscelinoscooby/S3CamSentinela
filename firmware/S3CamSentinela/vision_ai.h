#pragma once
#include <Arduino.h>
#include <vector>
#include <list>
#include "esp_heap_caps.h"

#include "dl_model_base.hpp"
#include "dl_module_creator.hpp"
#include "dl_module_resize.hpp"
#include "dl_module_global_average_pool.hpp"
#include "dl_module_sigmoid.hpp"
#include "dl_module_hard_sigmoid.hpp"
#include "dl_module_hard_swish.hpp"
#include "dl_module_concat.hpp"
#include "dl_module_relu.hpp"
#include "dl_module_reshape.hpp"
#include "dl_image_define.hpp"
#include "dl_image_jpeg.hpp"
#include "dl_image_preprocessor.hpp"
#include "dl_detect_base.hpp"
#include "dl_detect_pico_postprocessor.hpp"
#include "pedestrian_model_data.h"

// ============================================================
// Pipeline de Visao em 2 Estagios (inspirado no DFR1154-ai-camera)
// Estagio 1: Deteccao de movimento em grade 16x12 com fundo EMA
// Estagio 2: IA de deteccao de pessoas (ESP-DL PicoDet INT8 PIE)
// ============================================================

struct PersonBox {
  int x1, y1, x2, y2;
  float score;
};

struct VisionResult {
  bool motionDetected = false;
  float motionPercent = 0.0f;
  uint8_t avgBrightness = 0;

  bool aiRan = false;
  int personCount = 0;
  float bestScore = 0.0f;
  uint32_t inferMs = 0;
  uint16_t imgWidth = 0;
  uint16_t imgHeight = 0;
  std::vector<PersonBox> boxes;
};

// Despachante Conv INT8 PIE SIMD definido em dl_resize_compat.cpp
extern dl::module::Module *createConvS8PieModule(fbs::FbsModel *fbs_model, std::string node_name);

// Detector PicoDet rodando direto da Flash RODATA com aceleracao ESP32-S3 PIE
class PersonPicoDetector : public dl::detect::DetectImpl {
public:
  bool ok = false;

  PersonPicoDetector(float score_thr = 0.70f, float nms_thr = 0.50f) {
    // Registra operadores padrao da lib esp-dl + kernels S8 PIE + ops faltantes no 4.0.0
    auto *mc = dl::module::ModuleCreator::get_instance();
    mc->register_dl_modules();
    mc->register_module("Conv",              createConvS8PieModule);
    mc->register_module("GlobalAveragePool", dl::module::GlobalAveragePool::deserialize);
    mc->register_module("Resize",            dl::module::Resize::deserialize);
    mc->register_module("Sigmoid",           dl::module::Sigmoid::deserialize);
    mc->register_module("HardSigmoid",       dl::module::HardSigmoid::deserialize);
    mc->register_module("HardSwish",         dl::module::HardSwish::deserialize);
    mc->register_module("Concat",            dl::module::Concat::deserialize);
    mc->register_module("Relu",              dl::module::Relu::deserialize);
    mc->register_module("Reshape",           dl::module::Reshape::deserialize);

    m_model = new dl::Model(
      (const char *)PEDESTRIAN_MODEL_ESPDL,
      fbs::MODEL_LOCATION_IN_FLASH_RODATA
    );
    if (!m_model || m_model->get_inputs().empty()) {
      Serial.println("[IA] ERRO: Falha ao carregar grafo do modelo ESP-DL!");
      m_model = nullptr;
      m_image_preprocessor = nullptr;
      m_postprocessor = nullptr;
      return;
    }
    m_model->minimize();
    m_image_preprocessor = new dl::image::ImagePreprocessor(m_model, {0, 0, 0}, {1, 1, 1});
    m_postprocessor = new dl::detect::PicoPostprocessor(
      m_model,
      m_image_preprocessor,
      score_thr,
      nms_thr,
      10,
      {{8, 8, 4, 4}, {16, 16, 8, 8}, {32, 32, 16, 16}}
    );
    ok = true;
  }

  void debugPrintOutputs() {
    if (!m_model) return;
    for (auto &kv : m_model->get_outputs()) {
      dl::TensorBase *t = kv.second;
      int8_t mn = 127, mx = -128;
      int8_t *p = (int8_t *)t->data;
      for (size_t i = 0; i < t->size; i++) {
        if (p[i] < mn) mn = p[i];
        if (p[i] > mx) mx = p[i];
      }
      Serial.printf("[IA-DBG] out=%s dtype=%d exp=%d size=%u min=%d max=%d\n",
                    kv.first.c_str(), (int)t->dtype, t->exponent, (unsigned)t->size, mn, mx);
    }
  }
};

class VisionPipeline {
public:
  static constexpr int GRID_W = 16;
  static constexpr int GRID_H = 12;
  static constexpr int GRID_N = GRID_W * GRID_H;

  bool init(float scoreThr) {
    memset(bgModel, 0, sizeof(bgModel));
    bgInitialized = false;
    bgWarmupFrames = 0;
    confirmCounter = 0;

    Serial.println("[IA] Carregando modelo ESP-DL PicoDet (deteccao de pessoas)...");
    detector = new PersonPicoDetector(scoreThr, 0.50f);
    if (!detector || !detector->ok) {
      Serial.println("[IA] Falha ao inicializar detector (modo somente movimento ativo).");
      aiReady = false;
      return false;
    }
    aiReady = true;
    Serial.printf("[IA] Modelo pronto! PSRAM livre: %u bytes | Heap livre: %u bytes\n",
                  ESP.getFreePsram(), ESP.getFreeHeap());

    // Auto-teste rapido em frame preto 160x120 (deve detectar 0 pessoas!)
    uint8_t *blank = (uint8_t *)heap_caps_calloc(160 * 120 * 3, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (blank) {
      dl::image::img_t bimg = { blank, 160, 120, dl::image::DL_IMAGE_PIX_TYPE_RGB888 };
      auto &bdets = detector->run(bimg);
      Serial.printf("[IA-SELFTEST] Frame preto -> deteccoes=%u\n", (unsigned)bdets.size());
      detector->debugPrintOutputs();
      heap_caps_free(blank);
    }
    return true;
  }

  void setScoreThreshold(float thr) {
    if (aiReady && detector) {
      detector->set_score_thr(thr);
    }
  }

  bool isAiReady() const { return aiReady; }

  // Executa decodificacao JPEG -> Movimento (Estagio 1) -> IA Pessoa (Estagio 2) com suporte a ROI
  VisionResult analyzeJpeg(const uint8_t *jpgData, size_t jpgLen,
                           bool runMotion, int motionThr, float motionPctThr,
                           bool runAi, bool aiOnlyOnMotion, bool forceAi,
                           bool roiEnabled = false,
                           float roiX1 = 0.0f, float roiY1 = 0.0f,
                           float roiX2 = 1.0f, float roiY2 = 1.0f) {
    VisionResult res;
    if (!jpgData || jpgLen == 0) return res;

    dl::image::jpeg_img_t jpegImg = { (void *)jpgData, jpgLen };
    dl::image::img_t rgb = dl::image::sw_decode_jpeg(jpegImg, dl::image::DL_IMAGE_PIX_TYPE_RGB888);
    if (!rgb.data || rgb.width == 0 || rgb.height == 0) {
      return res;
    }

    res.imgWidth = rgb.width;
    res.imgHeight = rgb.height;

    // Estagio 1: Deteccao de movimento em grade 16x12 com fundo EMA (respeitando ROI)
    if (runMotion) {
      computeMotion(rgb, motionThr, motionPctThr, res, roiEnabled, roiX1, roiY1, roiX2, roiY2);
    }

    // Estagio 2: IA de pessoas (PicoDet INT8)
    bool shouldRunAi = aiReady && (forceAi || (runAi && (!aiOnlyOnMotion || res.motionDetected)));
    if (shouldRunAi) {
      uint32_t t0 = millis();
      auto &dets = detector->run(rgb);
      res.inferMs = millis() - t0;
      res.aiRan = true;

      for (auto &d : dets) {
        if (d.box.size() >= 4) {
          d.limit_box(rgb.width, rgb.height);
          // Se ROI estiver ativa, filtra deteccoes pelo centro da caixa
          if (roiEnabled) {
            float cx = (float)(d.box[0] + d.box[2]) / (2.0f * (float)rgb.width);
            float cy = (float)(d.box[1] + d.box[3]) / (2.0f * (float)rgb.height);
            if (cx < roiX1 || cx > roiX2 || cy < roiY1 || cy > roiY2) {
              continue;
            }
          }
          PersonBox pb;
          pb.x1 = d.box[0];
          pb.y1 = d.box[1];
          pb.x2 = d.box[2];
          pb.y2 = d.box[3];
          pb.score = d.score;
          res.boxes.push_back(pb);
          if (d.score > res.bestScore) res.bestScore = d.score;
        }
      }
      res.personCount = (int)res.boxes.size();
    }

    heap_caps_free(rgb.data);
    return res;
  }

  int updateConfirmation(bool personFound) {
    if (personFound) {
      confirmCounter++;
    } else {
      confirmCounter = 0;
    }
    return confirmCounter;
  }

  void resetBackground() {
    bgInitialized = false;
    bgWarmupFrames = 0;
  }

private:
  PersonPicoDetector *detector = nullptr;
  bool aiReady = false;

  float bgModel[GRID_N];
  bool bgInitialized = false;
  int bgWarmupFrames = 0;
  int confirmCounter = 0;

  void computeMotion(const dl::image::img_t &rgb, int pixelThr, float pctThr, VisionResult &res,
                     bool roiEnabled, float roiX1, float roiY1, float roiX2, float roiY2) {
    const uint8_t *px = (const uint8_t *)rgb.data;
    const int w = rgb.width;
    const int h = rgb.height;
    const int cellW = w / GRID_W;
    const int cellH = h / GRID_H;
    if (cellW <= 0 || cellH <= 0) return;

    const int step = 4;
    uint8_t curGrid[GRID_N];
    uint32_t totalLuma = 0;

    for (int gy = 0; gy < GRID_H; gy++) {
      int y0 = gy * cellH;
      int y1 = y0 + cellH;
      for (int gx = 0; gx < GRID_W; gx++) {
        int x0 = gx * cellW;
        int x1 = x0 + cellW;
        uint32_t sum = 0;
        uint32_t cnt = 0;
        for (int y = y0; y < y1; y += step) {
          const uint8_t *row = px + (y * w * 3);
          for (int x = x0; x < x1; x += step) {
            int idx = x * 3;
            sum += (uint32_t)(row[idx] * 77 + row[idx + 1] * 150 + row[idx + 2] * 29) >> 8;
            cnt++;
          }
        }
        uint8_t avg = cnt ? (uint8_t)(sum / cnt) : 0;
        curGrid[gy * GRID_W + gx] = avg;
        totalLuma += avg;
      }
    }

    res.avgBrightness = (uint8_t)(totalLuma / GRID_N);

    if (!bgInitialized) {
      for (int i = 0; i < GRID_N; i++) bgModel[i] = (float)curGrid[i];
      bgInitialized = true;
      bgWarmupFrames = 1;
      res.motionDetected = false;
      res.motionPercent = 0.0f;
      return;
    }

    int changedBlocks = 0;
    int activeCells = 0;
    for (int gy = 0; gy < GRID_H; gy++) {
      float cy = ((float)gy + 0.5f) / (float)GRID_H;
      for (int gx = 0; gx < GRID_W; gx++) {
        int i = gy * GRID_W + gx;
        float cx = ((float)gx + 0.5f) / (float)GRID_W;
        bool inRoi = !roiEnabled || (cx >= roiX1 && cx <= roiX2 && cy >= roiY1 && cy <= roiY2);

        float diff = fabsf((float)curGrid[i] - bgModel[i]);
        bool active = (diff >= (float)pixelThr);
        if (inRoi) {
          activeCells++;
          if (active) changedBlocks++;
        }
        float alpha = active ? 0.985f : 0.92f;
        bgModel[i] = alpha * bgModel[i] + (1.0f - alpha) * (float)curGrid[i];
      }
    }

    if (bgWarmupFrames < 4 || activeCells == 0) {
      bgWarmupFrames++;
      res.motionDetected = false;
      res.motionPercent = 0.0f;
      return;
    }

    float pct = (100.0f * (float)changedBlocks) / (float)activeCells;
    res.motionPercent = pct;

    if (pct >= pctThr && pct <= 65.0f) {
      res.motionDetected = true;
    } else {
      res.motionDetected = false;
    }
  }
};
