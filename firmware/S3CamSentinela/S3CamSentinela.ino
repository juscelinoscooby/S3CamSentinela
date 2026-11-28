// ============================================================
// S3CamSentinela v2.0 - Camera de Seguranca com IA Local (ESP32-S3-CAM)
// Criado por Juscelino (@juscelinoscooby)
//
// Recursos V2.0:
//   - ESP32-S3-WROOM-1 N16R8 (16MB Flash QIO + 8MB OPI PSRAM) + OV2640
//   - IA local de deteccao de pessoas (Espressif ESP-DL PicoDet INT8 PIE)
//   - Deteccao de movimento em grade 16x12 + Zona de Deteccao (ROI)
//   - Modo Armado / Desarmado + Agendamento por Horario (NTP)
//   - Dashboard Web em Portugues + Stream MJPEG (:81) + Login Basic Auth
//   - Web OTA (.bin pelo navegador - 2 slots de 6,5 MB no partitions.csv)
//   - Integracao nativa Home Assistant (MQTT Auto-Discovery zero-deps)
//   - Acionamento de Hardware (Rele / Buzzer / Refletor / LED em GPIO livre)
//   - Gravacao de Fotos JPG + Clipes Curtos AVI (MJPEG) + FIFO no MicroSD
//   - Alertas com foto no Telegram + Integracao Hermes Agent (WhatsApp)
//
// Configuracao na Arduino IDE (Ferramentas):
//   Placa: ESP32S3 Dev Module | PSRAM: OPI PSRAM | Flash: 16MB
//   Flash Mode: QIO 80MHz | Partition: Custom (partitions.csv) | USB CDC: Disabled
// ============================================================

#include <Arduino.h>
#include <WiFi.h>
#include <Update.h>
#include <time.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "mbedtls/base64.h"

#include "board_pins.h"
#include "app_config.h"
#include "vision_ai.h"
#include "sd_storage.h"
#include "avi_recorder.h"
#include "alert_log.h"
#include "telegram_client.h"
#include "mqtt_ha.h"
#include "web_ui.h"

// Instancias globais
static ConfigStore store;
static VisionPipeline vision;
static SdStorage storage;
static AviRecorder avi;
static AlertLogger alertLog;
static TelegramNotifier telegram;
static HaMqttClient mqtt;

static httpd_handle_t webHttpd = NULL;
static httpd_handle_t streamHttpd = NULL;

// Sincronizacao entre captura, stream e IA
static SemaphoreHandle_t camMutex = NULL;
static SemaphoreHandle_t stateMutex = NULL;

static bool cameraReady = false;
static bool apModeActive = false;
static String streamKey = "";
static VisionResult lastVision;
static unsigned long lastAlertMs = 0;
static unsigned long lastTimelapseMs = 0;

// Estado do Rele / Buzzer / Refletor
static bool relayActiveState = false;
static unsigned long relayOffAtMs = 0;
static int configuredRelayPin = -1;

// Estado MQTT
static unsigned long lastMqttTryMs = 0;
static unsigned long lastMqttPubMs = 0;
static volatile bool reqMqttReconnect = false;
static volatile bool reqMqttPublishNow = false;

// Flags de acoes manuais (executadas na task de visao que tem stack de 16KB)
static volatile bool reqRunAiNow = false;
static volatile bool reqTestTelegram = false;
static volatile bool reqDetectChatId = false;
static volatile bool reqSaveSdNow = false;
static volatile bool reqRemountSd = false;
static volatile bool reqRecordAvi = false;

// ============================================================
// Utilitarios (JSON escape + URL decode)
// ============================================================

static String jsonEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') continue;
    else out += c;
  }
  return out;
}

static String urlDecode(const String &s) {
  String out;
  out.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '+') {
      out += ' ';
    } else if (c == '%' && i + 2 < s.length()) {
      char hex[3] = { s[i + 1], s[i + 2], 0 };
      out += (char)strtol(hex, nullptr, 16);
      i += 2;
    } else {
      out += c;
    }
  }
  return out;
}

static bool getFormParam(const String &body, const char *key, String &valOut) {
  String needle = String(key) + "=";
  int start = 0;
  while (start <= (int)body.length()) {
    int amp = body.indexOf('&', start);
    String pair = (amp < 0) ? body.substring(start) : body.substring(start, amp);
    if (pair.startsWith(needle)) {
      valOut = urlDecode(pair.substring(needle.length()));
      return true;
    }
    if (amp < 0) break;
    start = amp + 1;
  }
  return false;
}

// ============================================================
// Modo Armado / Agendamento por Horario
// ============================================================

static bool isInScheduleWindow() {
  if (!store.cfg.scheduleEnabled) return true;
  struct tm ti;
  if (!getLocalTime(&ti, 5)) return true; // se NTP ainda nao sincronizou, mantem ativo
  int h = ti.tm_hour;
  int s = store.cfg.schedStartH;
  int e = store.cfg.schedEndH;
  if (s == e) return true;
  if (s < e) return (h >= s && h < e);
  return (h >= s || h < e); // cruza meia-noite (ex: 22h ate 6h)
}

static bool isEffectiveArmed() {
  return store.cfg.armed && isInScheduleWindow();
}

// ============================================================
// Acionamento de Hardware (Rele / Buzzer / Refletor / LED)
// ============================================================

static bool isSafeRelayPin(int pin) {
  return (pin == 1 || pin == 2 || pin == 41 || pin == 42 || pin == 47 || pin == 48);
}

static void writeRelayHardware(bool on) {
  if (!isSafeRelayPin(configuredRelayPin)) return;
  int lvl = on ? (store.cfg.relayActiveLow ? LOW : HIGH)
               : (store.cfg.relayActiveLow ? HIGH : LOW);
  digitalWrite(configuredRelayPin, lvl);
}

static void setupRelayPin() {
  if (!store.cfg.relayEnabled || !isSafeRelayPin(store.cfg.relayPin)) {
    relayActiveState = false;
    relayOffAtMs = 0;
    configuredRelayPin = -1;
    return;
  }
  configuredRelayPin = store.cfg.relayPin;
  pinMode(configuredRelayPin, OUTPUT);
  relayActiveState = false;
  relayOffAtMs = 0;
  writeRelayHardware(false);
  Serial.printf("[RELE] GPIO %d configurado (ativo=%s)\n",
                configuredRelayPin, store.cfg.relayActiveLow ? "LOW" : "HIGH");
}

static bool setRelay(bool on, int pulseSec = 0) {
  if (!store.cfg.relayEnabled || !isSafeRelayPin(store.cfg.relayPin)) return false;
  if (configuredRelayPin != store.cfg.relayPin) setupRelayPin();
  relayActiveState = on;
  writeRelayHardware(on);
  if (on && pulseSec > 0) {
    relayOffAtMs = millis() + (unsigned long)pulseSec * 1000UL;
  } else {
    relayOffAtMs = 0;
  }
  reqMqttPublishNow = true;
  return true;
}

static void tickRelayTimer() {
  if (relayActiveState && relayOffAtMs > 0 && (long)(millis() - relayOffAtMs) >= 0) {
    setRelay(false);
    Serial.println("[RELE] Pulso encerrado (saida desligada).");
  }
}

// ============================================================
// Autenticacao HTTP Basic Auth (porta 80) + Stream Key (porta 81)
// ============================================================

static String buildExpectedAuthHeader() {
  String creds = store.cfg.webUser + ":" + store.cfg.webPass;
  unsigned char out[160];
  size_t outLen = 0;
  mbedtls_base64_encode(out, sizeof(out), &outLen, (const unsigned char *)creds.c_str(), creds.length());
  out[outLen] = '\0';
  return String("Basic ") + String((const char *)out);
}

static bool checkAuth(httpd_req_t *req) {
  if (!store.cfg.webAuthEnabled) return true;
  size_t hdrLen = httpd_req_get_hdr_value_len(req, "Authorization");
  if (hdrLen > 0 && hdrLen < 192) {
    char buf[196];
    if (httpd_req_get_hdr_value_str(req, "Authorization", buf, sizeof(buf)) == ESP_OK) {
      if (String(buf) == buildExpectedAuthHeader()) {
        return true;
      }
    }
  }
  httpd_resp_set_status(req, "401 Unauthorized");
  httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"S3-CAM Sentinela\"");
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  httpd_resp_send(req, "Login obrigatorio (S3-CAM Sentinela).", HTTPD_RESP_USE_STRLEN);
  return false;
}

static void initStreamKey() {
  char buf[20];
  snprintf(buf, sizeof(buf), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
  streamKey = String(buf);
}

// ============================================================
// Captura segura de JPEG para PSRAM (libera o DMA da camera rapido)
// ============================================================

static uint8_t *grabJpegCopy(size_t &outLen) {
  outLen = 0;
  if (!cameraReady || !camMutex) return nullptr;
  if (xSemaphoreTake(camMutex, pdMS_TO_TICKS(1500)) != pdTRUE) return nullptr;

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    xSemaphoreGive(camMutex);
    return nullptr;
  }

  uint8_t *copy = (uint8_t *)heap_caps_malloc(fb->len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!copy) copy = (uint8_t *)malloc(fb->len);
  if (copy) {
    memcpy(copy, fb->buf, fb->len);
    outLen = fb->len;
  }

  esp_camera_fb_return(fb);
  xSemaphoreGive(camMutex);
  return copy;
}

// ============================================================
// Inicializacao da Camera (OV2640 - ESP32-S3-CAM N16R8)
// ============================================================

static framesize_t mapFrameSize(int idx) {
  if (idx == 0) return FRAMESIZE_QVGA;
  if (idx == 2) return FRAMESIZE_SVGA;
  return FRAMESIZE_VGA;
}

static void frameSizeDims(int idx, uint16_t &w, uint16_t &h) {
  if (idx == 0) { w = 320; h = 240; }
  else if (idx == 2) { w = 800; h = 600; }
  else { w = 640; h = 480; }
}

static bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = CAM_PIN_Y2;
  config.pin_d1       = CAM_PIN_Y3;
  config.pin_d2       = CAM_PIN_Y4;
  config.pin_d3       = CAM_PIN_Y5;
  config.pin_d4       = CAM_PIN_Y6;
  config.pin_d5       = CAM_PIN_Y7;
  config.pin_d6       = CAM_PIN_Y8;
  config.pin_d7       = CAM_PIN_Y9;
  config.pin_xclk     = CAM_PIN_XCLK;
  config.pin_pclk     = CAM_PIN_PCLK;
  config.pin_vsync    = CAM_PIN_VSYNC;
  config.pin_href     = CAM_PIN_HREF;
  config.pin_sccb_sda = CAM_PIN_SIOD;
  config.pin_sccb_scl = CAM_PIN_SIOC;
  config.pin_pwdn     = CAM_PIN_PWDN;
  config.pin_reset    = CAM_PIN_RESET;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  config.frame_size   = mapFrameSize(store.cfg.frameSize);
  config.jpeg_quality = 12;
  config.fb_count     = 2;
  config.fb_location  = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.grab_mode    = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[CAM] Erro ao inicializar camera: 0x%x\n", err);
    return false;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    s->set_vflip(s, store.cfg.vflip);
    s->set_hmirror(s, store.cfg.hmirror);
    Serial.printf("[CAM] Sensor OK! PID=0x%04X\n", s->id.PID);
  }

  for (int i = 0; i < 4; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
    delay(60);
  }
  return true;
}

// ============================================================
// Gravador de Clipe Curto AVI (MJPEG) no MicroSD
// ============================================================

static String recordAviClip(const char *reason) {
  if (!storage.ready || !cameraReady || avi.recording) return "";

  storage.enforceRetention("eventos", store.cfg.sdMaxFiles, store.cfg.sdMinFreeMB);
  uint16_t w = 640, h = 480;
  frameSizeDims(store.cfg.frameSize, w, h);

  String path = storage.makeFilename("eventos", "clip", "avi");
  if (!avi.begin(path, w, h, 6)) {
    Serial.println("[AVI] Falha ao criar arquivo AVI no MicroSD.");
    return "";
  }

  int durSec = constrain(store.cfg.aviDurationSec, 3, 15);
  unsigned long tStart = millis();
  unsigned long endMs = tStart + (unsigned long)durSec * 1000UL;
  Serial.printf("[AVI] Gravando clipe %s (%ds, %ux%u)...\n", path.c_str(), durSec, w, h);

  while (millis() < endMs) {
    size_t len = 0;
    uint8_t *jpg = grabJpegCopy(len);
    if (jpg && len > 0) {
      avi.addFrame(jpg, len);
      free(jpg);
    }
    tickRelayTimer();
    vTaskDelay(pdMS_TO_TICKS(130));
  }

  uint32_t elapsed = millis() - tStart;
  uint32_t frames = avi.finish(elapsed);
  storage.lastSavedPath = path;
  storage.savedEvents++;
  storage.refreshStats();

  String msg = String("Clipe AVI (") + reason + "): " + String(frames) + " frames em " +
               String(elapsed / 1000.0f, 1) + "s.";
  Serial.println("[AVI] " + msg + " -> " + path);
  alertLog.add("AVI", msg, path, storage.ready);
  return path;
}

// ============================================================
// Callback MQTT (Comandos vindos do Home Assistant)
// ============================================================

static void onMqttCommand(const String &topic, const String &payload) {
  String p = payload;
  p.trim();
  p.toUpperCase();
  Serial.printf("[MQTT] Comando recebido: %s => %s\n", topic.c_str(), p.c_str());

  if (topic.endsWith("/armed/set")) {
    bool want = (p == "ON" || p == "1" || p == "TRUE");
    store.cfg.armed = want;
    store.save();
    alertLog.add("MQTT", String("Home Assistant alterou modo para ") + (want ? "ARMADO." : "DESARMADO."), "", storage.ready);
    reqMqttPublishNow = true;
  } else if (topic.endsWith("/relay/set")) {
    bool want = (p == "ON" || p == "1" || p == "TRUE");
    if (setRelay(want, 0)) {
      alertLog.add("MQTT", String("Home Assistant ") + (want ? "ligou" : "desligou") + " a saida rele.", "", storage.ready);
    }
  }
}

// ============================================================
// Task FreeRTOS de Visao + IA + MicroSD + AVI + Telegram (Stack 16 KB)
// ============================================================

static void visionTask(void *param) {
  (void)param;
  unsigned long lastLoopMs = 0;

  while (true) {
    unsigned long now = millis();
    tickRelayTimer();

    // 1) Acao manual: Detectar Chat ID via getUpdates
    if (reqDetectChatId) {
      reqDetectChatId = false;
      String found = telegram.detectChatId(store.cfg.tgToken);
      if (found.length() > 0) {
        store.cfg.tgChatId = found;
        store.save();
      }
    }

    // 1b) Acao manual: Testar Telegram
    if (reqTestTelegram) {
      reqTestTelegram = false;
      size_t jpgLen = 0;
      uint8_t *jpg = grabJpegCopy(jpgLen);
      if (jpg && jpgLen > 0) {
        String cap = "Teste S3-CAM Sentinela v2.0 OK! IP: " +
                     (apModeActive ? WiFi.softAPIP().toString() : WiFi.localIP().toString());
        bool ok = telegram.sendPhoto(store.cfg.tgToken, store.cfg.tgChatId, jpg, jpgLen, cap);
        alertLog.add("TELEGRAM", ok ? "Foto de teste enviada com sucesso." : telegram.lastResult, "", storage.ready);
        free(jpg);
      }
    }

    // 2) Acao manual: Remontar MicroSD
    if (reqRemountSd) {
      reqRemountSd = false;
      bool ok = storage.init();
      alertLog.add("SD", ok ? ("MicroSD montado: " + storage.statusMsg) : storage.statusMsg, "", ok);
    }

    // 2b) Acao manual: Salvar foto no MicroSD
    if (reqSaveSdNow) {
      reqSaveSdNow = false;
      size_t jpgLen = 0;
      uint8_t *jpg = grabJpegCopy(jpgLen);
      if (jpg && jpgLen > 0) {
        String saved = storage.saveJpeg("eventos", "manual", jpg, jpgLen, store.cfg.sdMaxFiles, store.cfg.sdMinFreeMB);
        if (saved.length()) alertLog.add("SD", "Foto manual salva no MicroSD.", saved, storage.ready);
        free(jpg);
      }
    }

    // 2c) Acao manual: Gravar Clipe AVI
    if (reqRecordAvi) {
      reqRecordAvi = false;
      recordAviClip("manual");
    }

    // 3) Timelapse periodico no MicroSD
    if (storage.ready && store.cfg.timelapseEnabled &&
        (now - lastTimelapseMs >= (unsigned long)store.cfg.timelapseIntervalS * 1000UL)) {
      lastTimelapseMs = now;
      size_t jpgLen = 0;
      uint8_t *jpg = grabJpegCopy(jpgLen);
      if (jpg && jpgLen > 0) {
        String saved = storage.saveJpeg("timelapse", "tl", jpg, jpgLen, store.cfg.sdMaxFiles, store.cfg.sdMinFreeMB);
        if (saved.length()) alertLog.add("SD", "Timelapse capturado.", saved, storage.ready);
        free(jpg);
      }
    }

    // 4) Pipeline de Movimento + IA de Pessoas (roda a cada ~600 ms ou sob demanda)
    bool forceAi = reqRunAiNow;
    if (forceAi) reqRunAiNow = false;

    if (cameraReady && (forceAi || (now - lastLoopMs >= 600))) {
      lastLoopMs = now;
      if (forceAi || store.cfg.motionEnabled || store.cfg.aiEnabled) {
        size_t jpgLen = 0;
        uint8_t *jpg = grabJpegCopy(jpgLen);
        if (jpg && jpgLen > 0) {
          VisionResult vr = vision.analyzeJpeg(
            jpg, jpgLen,
            store.cfg.motionEnabled,
            store.cfg.motionThreshold,
            store.cfg.motionTriggerPct,
            store.cfg.aiEnabled,
            store.cfg.aiOnlyOnMotion,
            forceAi,
            store.cfg.roiEnabled,
            store.cfg.roiX1,
            store.cfg.roiY1,
            store.cfg.roiX2,
            store.cfg.roiY2
          );

          if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            lastVision = vr;
            xSemaphoreGive(stateMutex);
          }

          bool shouldRecordAviAfter = false;

          if (vr.aiRan) {
            int hits = vision.updateConfirmation(vr.personCount > 0);
            if (forceAi || vr.personCount > 0) {
              Serial.printf("[IA] Pessoas=%d | Melhor=%.0f%% | Mov=%.1f%% | Tempo=%lu ms | Hits=%d | Armado=%d\n",
                            vr.personCount, vr.bestScore * 100.0f, vr.motionPercent,
                            (unsigned long)vr.inferMs, hits, isEffectiveArmed() ? 1 : 0);
            }

            bool confirmed = (vr.personCount > 0 && hits >= store.cfg.aiConfirmFrames);
            bool cooldownOk = (lastAlertMs == 0 || (now - lastAlertMs >= (unsigned long)store.cfg.alertCooldownSec * 1000UL));

            if (confirmed && cooldownOk && isEffectiveArmed()) {
              lastAlertMs = now;
              String savedPath = "";

              // Salva foto do evento no MicroSD (com rotacao FIFO)
              if (storage.ready && store.cfg.sdSaveEvents) {
                savedPath = storage.saveJpeg("eventos", "pessoa", jpg, jpgLen, store.cfg.sdMaxFiles, store.cfg.sdMinFreeMB);
              }

              // Dispara pulso no Rele / Buzzer / Refletor (se habilitado)
              if (store.cfg.relayEnabled) {
                if (setRelay(true, store.cfg.relayPulseSec)) {
                  alertLog.add("RELE", "Saida GPIO " + String(store.cfg.relayPin) + " acionada por " +
                               String(store.cfg.relayPulseSec) + "s.", savedPath, storage.ready);
                }
              }

              String detMsg = "Pessoas: " + String(vr.personCount) +
                              " | Confianca: " + String((int)(vr.bestScore * 100)) + "%" +
                              " | Movimento: " + String(vr.motionPercent, 1) + "%";
              alertLog.add("PESSOA", detMsg, savedPath, storage.ready);
              reqMqttPublishNow = true;

              // Envia alerta no Telegram (se ativado)
              if (store.cfg.tgEnabled && !apModeActive) {
                String cap = "Alerta S3-CAM Sentinela!\n" + detMsg;
                bool ok = telegram.sendPhoto(store.cfg.tgToken, store.cfg.tgChatId, jpg, jpgLen, cap);
                alertLog.add("TELEGRAM", ok ? "Alerta com foto enviado." : telegram.lastResult, savedPath, storage.ready);
              }

              if (store.cfg.aviEnabled && storage.ready) {
                shouldRecordAviAfter = true;
              }
            }
          }

          free(jpg);

          if (shouldRecordAviAfter) {
            recordAviClip("pessoa");
          }
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// ============================================================
// Handlers HTTP (Porta 80: Dashboard + API | Porta 81: MJPEG)
// ============================================================

static esp_err_t indexHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  return httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
}

static esp_err_t captureHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  size_t len = 0;
  uint8_t *jpg = grabJpegCopy(len);
  if (!jpg || len == 0) {
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  esp_err_t res = httpd_resp_send(req, (const char *)jpg, len);
  free(jpg);
  return res;
}

static esp_err_t statusHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  VisionResult snap;
  if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    snap = lastVision;
    xSemaphoreGive(stateMutex);
  }

  bool effArmed = isEffectiveArmed();
  String ip = apModeActive ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  String json = "{";
  json += "\"version\":\"2.0.0\",";
  json += "\"ip\":\"" + ip + "\",";
  json += "\"now\":\"" + jsonEscape(alertLog.currentDateTime()) + "\",";
  json += "\"apMode\":" + String(apModeActive ? "true" : "false") + ",";
  json += "\"streamKey\":\"" + streamKey + "\",";
  json += "\"armed\":" + String(store.cfg.armed ? "true" : "false") + ",";
  json += "\"scheduleEnabled\":" + String(store.cfg.scheduleEnabled ? "true" : "false") + ",";
  json += "\"effectiveArmed\":" + String(effArmed ? "true" : "false") + ",";
  json += "\"roiEnabled\":" + String(store.cfg.roiEnabled ? "true" : "false") + ",";
  json += "\"roiX1\":" + String(store.cfg.roiX1, 3) + ",";
  json += "\"roiY1\":" + String(store.cfg.roiY1, 3) + ",";
  json += "\"roiX2\":" + String(store.cfg.roiX2, 3) + ",";
  json += "\"roiY2\":" + String(store.cfg.roiY2, 3) + ",";
  json += "\"relayEnabled\":" + String(store.cfg.relayEnabled ? "true" : "false") + ",";
  json += "\"relayOn\":" + String(relayActiveState ? "true" : "false") + ",";
  json += "\"aviRecording\":" + String(avi.recording ? "true" : "false") + ",";
  json += "\"mqttConnected\":" + String(mqtt.isConnected() ? "true" : "false") + ",";
  json += "\"mqttStatus\":\"" + jsonEscape(mqtt.lastStatus) + "\",";
  json += "\"aiReady\":" + String(vision.isAiReady() ? "true" : "false") + ",";
  json += "\"motion\":" + String(snap.motionDetected ? "true" : "false") + ",";
  json += "\"motionPct\":" + String(snap.motionPercent, 1) + ",";
  json += "\"personCount\":" + String(snap.personCount) + ",";
  json += "\"bestScore\":" + String(snap.bestScore, 3) + ",";
  json += "\"inferMs\":" + String(snap.inferMs) + ",";
  json += "\"imgW\":" + String(snap.imgWidth) + ",";
  json += "\"imgH\":" + String(snap.imgHeight) + ",";
  json += "\"freePsram\":" + String(ESP.getFreePsram()) + ",";
  json += "\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"sdReady\":" + String(storage.ready ? "true" : "false") + ",";
  json += "\"sdStatus\":\"" + jsonEscape(storage.statusMsg) + "\",";
  json += "\"sdTotalMB\":" + String((unsigned long)storage.totalMB) + ",";
  json += "\"sdUsedMB\":" + String((unsigned long)storage.usedMB) + ",";
  json += "\"sdFreeMB\":" + String((unsigned long)storage.freeMB) + ",";
  json += "\"sdPruned\":" + String(storage.prunedCount) + ",";
  json += "\"sdEvents\":" + String(storage.savedEvents) + ",";
  json += "\"sdTl\":" + String(storage.savedTimelapse) + ",";
  json += "\"sdLast\":\"" + jsonEscape(storage.lastSavedPath) + "\",";
  json += "\"tgSent\":" + String(telegram.sentCount) + ",";
  json += "\"tgLast\":\"" + jsonEscape(telegram.lastResult) + "\",";
  json += "\"boxes\":[";
  for (size_t i = 0; i < snap.boxes.size(); i++) {
    if (i > 0) json += ",";
    const auto &b = snap.boxes[i];
    json += "{\"x1\":" + String(b.x1) + ",\"y1\":" + String(b.y1) +
            ",\"x2\":" + String(b.x2) + ",\"y2\":" + String(b.y2) +
            ",\"score\":" + String(b.score, 3) + "}";
  }
  json += "]}";

  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t getConfigHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  const auto &c = store.cfg;
  String json = "{";
  json += "\"webAuthEnabled\":" + String(c.webAuthEnabled ? "true" : "false") + ",";
  json += "\"webUser\":\"" + jsonEscape(c.webUser) + "\",";
  json += "\"wifiSsid\":\"" + jsonEscape(c.wifiSsid) + "\",";
  json += "\"tzOffsetH\":" + String(c.tzOffsetH) + ",";
  json += "\"armed\":" + String(c.armed ? "true" : "false") + ",";
  json += "\"scheduleEnabled\":" + String(c.scheduleEnabled ? "true" : "false") + ",";
  json += "\"schedStartH\":" + String(c.schedStartH) + ",";
  json += "\"schedEndH\":" + String(c.schedEndH) + ",";
  json += "\"roiEnabled\":" + String(c.roiEnabled ? "true" : "false") + ",";
  json += "\"roiX1\":" + String(c.roiX1, 3) + ",";
  json += "\"roiY1\":" + String(c.roiY1, 3) + ",";
  json += "\"roiX2\":" + String(c.roiX2, 3) + ",";
  json += "\"roiY2\":" + String(c.roiY2, 3) + ",";
  json += "\"tgEnabled\":" + String(c.tgEnabled ? "true" : "false") + ",";
  json += "\"tgToken\":\"" + jsonEscape(c.tgToken) + "\",";
  json += "\"tgChatId\":\"" + jsonEscape(c.tgChatId) + "\",";
  json += "\"mqttEnabled\":" + String(c.mqttEnabled ? "true" : "false") + ",";
  json += "\"mqttHost\":\"" + jsonEscape(c.mqttHost) + "\",";
  json += "\"mqttPort\":" + String(c.mqttPort) + ",";
  json += "\"mqttUser\":\"" + jsonEscape(c.mqttUser) + "\",";
  json += "\"mqttPrefix\":\"" + jsonEscape(c.mqttPrefix) + "\",";
  json += "\"relayEnabled\":" + String(c.relayEnabled ? "true" : "false") + ",";
  json += "\"relayPin\":" + String(c.relayPin) + ",";
  json += "\"relayActiveLow\":" + String(c.relayActiveLow ? "true" : "false") + ",";
  json += "\"relayPulseSec\":" + String(c.relayPulseSec) + ",";
  json += "\"motionEnabled\":" + String(c.motionEnabled ? "true" : "false") + ",";
  json += "\"motionThreshold\":" + String(c.motionThreshold) + ",";
  json += "\"motionTriggerPct\":" + String(c.motionTriggerPct, 1) + ",";
  json += "\"aiEnabled\":" + String(c.aiEnabled ? "true" : "false") + ",";
  json += "\"aiOnlyOnMotion\":" + String(c.aiOnlyOnMotion ? "true" : "false") + ",";
  json += "\"aiScoreThr\":" + String(c.aiScoreThr, 2) + ",";
  json += "\"aiConfirmFrames\":" + String(c.aiConfirmFrames) + ",";
  json += "\"alertCooldownSec\":" + String(c.alertCooldownSec) + ",";
  json += "\"sdSaveEvents\":" + String(c.sdSaveEvents ? "true" : "false") + ",";
  json += "\"sdMaxFiles\":" + String(c.sdMaxFiles) + ",";
  json += "\"sdMinFreeMB\":" + String(c.sdMinFreeMB) + ",";
  json += "\"timelapseEnabled\":" + String(c.timelapseEnabled ? "true" : "false") + ",";
  json += "\"timelapseIntervalS\":" + String(c.timelapseIntervalS) + ",";
  json += "\"aviEnabled\":" + String(c.aviEnabled ? "true" : "false") + ",";
  json += "\"aviDurationSec\":" + String(c.aviDurationSec) + ",";
  json += "\"frameSize\":" + String(c.frameSize) + ",";
  json += "\"vflip\":" + String(c.vflip) + ",";
  json += "\"hmirror\":" + String(c.hmirror);
  json += "}";

  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t postConfigHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  int totalLen = req->content_len;
  if (totalLen <= 0 || totalLen > 4096) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Body invalido");
    return ESP_FAIL;
  }

  char *buf = (char *)malloc(totalLen + 1);
  if (!buf) {
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  int received = 0;
  while (received < totalLen) {
    int r = httpd_req_recv(req, buf + received, totalLen - received);
    if (r <= 0) {
      free(buf);
      return ESP_FAIL;
    }
    received += r;
  }
  buf[totalLen] = '\0';
  String body(buf);
  free(buf);

  String v;
  bool wifiChanged = false;
  bool mqttChanged = false;
  bool relayChanged = false;

  if (getFormParam(body, "webAuthEnabled", v)) store.cfg.webAuthEnabled = (v == "1");
  if (getFormParam(body, "webUser", v) && v.length() > 0) store.cfg.webUser = v;
  if (getFormParam(body, "webPass", v) && v.length() > 0) store.cfg.webPass = v;
  if (getFormParam(body, "wifiSsid", v) && v.length() > 0 && v != store.cfg.wifiSsid) {
    store.cfg.wifiSsid = v;
    wifiChanged = true;
  }
  if (getFormParam(body, "wifiPass", v) && v.length() > 0) {
    store.cfg.wifiPass = v;
    wifiChanged = true;
  }
  if (getFormParam(body, "tzOffsetH", v)) {
    int tz = constrain(v.toInt(), -12, 14);
    if (tz != store.cfg.tzOffsetH) {
      store.cfg.tzOffsetH = tz;
      configTime(store.cfg.tzOffsetH * 3600, 0, "pool.ntp.org", "a.st1.ntp.br");
    }
  }

  if (getFormParam(body, "armed", v)) { store.cfg.armed = (v == "1"); reqMqttPublishNow = true; }
  if (getFormParam(body, "scheduleEnabled", v)) store.cfg.scheduleEnabled = (v == "1");
  if (getFormParam(body, "schedStartH", v)) store.cfg.schedStartH = constrain(v.toInt(), 0, 23);
  if (getFormParam(body, "schedEndH", v)) store.cfg.schedEndH = constrain(v.toInt(), 0, 23);

  if (getFormParam(body, "roiEnabled", v)) store.cfg.roiEnabled = (v == "1");
  if (getFormParam(body, "roiX1", v)) store.cfg.roiX1 = constrain(v.toFloat(), 0.0f, 0.95f);
  if (getFormParam(body, "roiY1", v)) store.cfg.roiY1 = constrain(v.toFloat(), 0.0f, 0.95f);
  if (getFormParam(body, "roiX2", v)) store.cfg.roiX2 = constrain(v.toFloat(), 0.05f, 1.0f);
  if (getFormParam(body, "roiY2", v)) store.cfg.roiY2 = constrain(v.toFloat(), 0.05f, 1.0f);

  if (getFormParam(body, "tgEnabled", v)) store.cfg.tgEnabled = (v == "1");
  if (getFormParam(body, "tgToken", v)) store.cfg.tgToken = v;
  if (getFormParam(body, "tgChatId", v)) store.cfg.tgChatId = v;

  if (getFormParam(body, "mqttEnabled", v)) { bool b = (v == "1"); if (b != store.cfg.mqttEnabled) mqttChanged = true; store.cfg.mqttEnabled = b; }
  if (getFormParam(body, "mqttHost", v)) { if (v != store.cfg.mqttHost) mqttChanged = true; store.cfg.mqttHost = v; }
  if (getFormParam(body, "mqttPort", v)) { int p = constrain(v.toInt(), 1, 65535); if (p != store.cfg.mqttPort) mqttChanged = true; store.cfg.mqttPort = p; }
  if (getFormParam(body, "mqttUser", v)) { if (v != store.cfg.mqttUser) mqttChanged = true; store.cfg.mqttUser = v; }
  if (getFormParam(body, "mqttPass", v) && v.length() > 0) { store.cfg.mqttPass = v; mqttChanged = true; }
  if (getFormParam(body, "mqttPrefix", v) && v.length() > 0) { if (v != store.cfg.mqttPrefix) mqttChanged = true; store.cfg.mqttPrefix = v; }

  if (getFormParam(body, "relayEnabled", v)) { store.cfg.relayEnabled = (v == "1"); relayChanged = true; }
  if (getFormParam(body, "relayPin", v)) {
    int pin = v.toInt();
    if (isSafeRelayPin(pin)) { store.cfg.relayPin = pin; relayChanged = true; }
  }
  if (getFormParam(body, "relayActiveLow", v)) { store.cfg.relayActiveLow = (v == "1"); relayChanged = true; }
  if (getFormParam(body, "relayPulseSec", v)) store.cfg.relayPulseSec = constrain(v.toInt(), 1, 60);

  if (getFormParam(body, "motionEnabled", v)) store.cfg.motionEnabled = (v == "1");
  if (getFormParam(body, "motionThreshold", v)) store.cfg.motionThreshold = constrain(v.toInt(), 10, 60);
  if (getFormParam(body, "motionTriggerPct", v)) store.cfg.motionTriggerPct = constrain(v.toFloat(), 1.0f, 50.0f);
  if (getFormParam(body, "aiEnabled", v)) store.cfg.aiEnabled = (v == "1");
  if (getFormParam(body, "aiOnlyOnMotion", v)) store.cfg.aiOnlyOnMotion = (v == "1");
  if (getFormParam(body, "aiScoreThr", v)) {
    store.cfg.aiScoreThr = constrain(v.toFloat(), 0.30f, 0.85f);
    vision.setScoreThreshold(store.cfg.aiScoreThr);
  }
  if (getFormParam(body, "aiConfirmFrames", v)) store.cfg.aiConfirmFrames = constrain(v.toInt(), 1, 5);
  if (getFormParam(body, "alertCooldownSec", v)) store.cfg.alertCooldownSec = constrain(v.toInt(), 5, 3600);
  if (getFormParam(body, "sdSaveEvents", v)) store.cfg.sdSaveEvents = (v == "1");
  if (getFormParam(body, "sdMaxFiles", v)) store.cfg.sdMaxFiles = constrain(v.toInt(), 20, 5000);
  if (getFormParam(body, "sdMinFreeMB", v)) store.cfg.sdMinFreeMB = constrain(v.toInt(), 50, 10000);
  if (getFormParam(body, "timelapseEnabled", v)) store.cfg.timelapseEnabled = (v == "1");
  if (getFormParam(body, "timelapseIntervalS", v)) store.cfg.timelapseIntervalS = constrain(v.toInt(), 10, 86400);
  if (getFormParam(body, "aviEnabled", v)) store.cfg.aviEnabled = (v == "1");
  if (getFormParam(body, "aviDurationSec", v)) store.cfg.aviDurationSec = constrain(v.toInt(), 3, 15);
  if (getFormParam(body, "frameSize", v)) {
    int fs = constrain(v.toInt(), 0, 2);
    if (fs != store.cfg.frameSize) {
      store.cfg.frameSize = fs;
      sensor_t *s = esp_camera_sensor_get();
      if (s && xSemaphoreTake(camMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        s->set_framesize(s, mapFrameSize(fs));
        xSemaphoreGive(camMutex);
        vision.resetBackground();
      }
    }
  }

  if (relayChanged) setupRelayPin();
  if (mqttChanged) reqMqttReconnect = true;
  store.save();

  String reply = wifiChanged
    ? "Salvo na NVS! Reinicie a placa para aplicar o novo Wi-Fi."
    : "Configuracoes salvas na NVS e aplicadas!";
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, reply.c_str(), reply.length());
}

static esp_err_t armHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  char query[64], valStr[16];
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
      httpd_query_key_value(query, "val", valStr, sizeof(valStr)) == ESP_OK) {
    store.cfg.armed = (atoi(valStr) != 0);
  } else {
    store.cfg.armed = !store.cfg.armed;
  }
  store.save();
  reqMqttPublishNow = true;
  String msg = store.cfg.armed ? "Camera ARMADA (alertas ativos)." : "Camera DESARMADA (alertas pausados).";
  alertLog.add("AGENDA", msg, "", storage.ready);
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, msg.c_str(), msg.length());
}

static esp_err_t relayHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  if (!store.cfg.relayEnabled) {
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_send(req, "Saida Rele desativada. Ative em Configuracoes > 4. Hardware.", HTTPD_RESP_USE_STRLEN);
  }
  char query[64], stStr[16] = "pulse";
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
    httpd_query_key_value(query, "state", stStr, sizeof(stStr));
  }
  String s(stStr);
  s.toLowerCase();
  String msg;
  if (s == "on" || s == "1") {
    setRelay(true, 0);
    msg = "Saida GPIO " + String(store.cfg.relayPin) + " LIGADA.";
  } else if (s == "off" || s == "0") {
    setRelay(false, 0);
    msg = "Saida GPIO " + String(store.cfg.relayPin) + " DESLIGADA.";
  } else {
    setRelay(true, store.cfg.relayPulseSec);
    msg = "Pulso de " + String(store.cfg.relayPulseSec) + "s disparado no GPIO " + String(store.cfg.relayPin) + "!";
  }
  alertLog.add("RELE", msg, "", storage.ready);
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, msg.c_str(), msg.length());
}

static esp_err_t otaHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  int totalLen = req->content_len;
  if (totalLen <= 1024) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Arquivo .bin invalido.");
    return ESP_FAIL;
  }

  Serial.printf("[OTA] Iniciando atualizacao via Web OTA (%d bytes)...\n", totalLen);
  if (!Update.begin((size_t)totalLen)) {
    String err = "Falha Update.begin: " + String(Update.errorString());
    Serial.println("[OTA] " + err);
    httpd_resp_set_status(req, "500 Internal Server Error");
    httpd_resp_send(req, err.c_str(), err.length());
    return ESP_FAIL;
  }

  uint8_t *buf = (uint8_t *)malloc(2048);
  if (!buf) {
    Update.abort();
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  int remaining = totalLen;
  while (remaining > 0) {
    int toRead = remaining > 2048 ? 2048 : remaining;
    int r = httpd_req_recv(req, (char *)buf, toRead);
    if (r <= 0) {
      if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
      free(buf);
      Update.abort();
      httpd_resp_send_500(req);
      return ESP_FAIL;
    }
    if (Update.write(buf, r) != (size_t)r) {
      String err = "Erro de gravacao OTA: " + String(Update.errorString());
      free(buf);
      Update.abort();
      httpd_resp_set_status(req, "500 Internal Server Error");
      httpd_resp_send(req, err.c_str(), err.length());
      return ESP_FAIL;
    }
    remaining -= r;
  }
  free(buf);

  if (!Update.end(true)) {
    String err = "Erro ao finalizar OTA: " + String(Update.errorString());
    Serial.println("[OTA] " + err);
    httpd_resp_set_status(req, "500 Internal Server Error");
    httpd_resp_send(req, err.c_str(), err.length());
    return ESP_FAIL;
  }

  Serial.println("[OTA] Firmware atualizado com sucesso! Reiniciando...");
  alertLog.add("OTA", "Firmware atualizado via Web OTA (" + String(totalLen / 1024) + " KB).", "", storage.ready);
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  httpd_resp_send(req, "Firmware atualizado via OTA! Reiniciando placa em 1 segundo...", HTTPD_RESP_USE_STRLEN);
  delay(800);
  ESP.restart();
  return ESP_OK;
}

static esp_err_t controlHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  char query[128], varName[32], valStr[16];
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
      httpd_query_key_value(query, "var", varName, sizeof(varName)) == ESP_OK &&
      httpd_query_key_value(query, "val", valStr, sizeof(valStr)) == ESP_OK) {
    int val = atoi(valStr);
    sensor_t *s = esp_camera_sensor_get();
    if (s && xSemaphoreTake(camMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
      if (strcmp(varName, "vflip") == 0) { s->set_vflip(s, val); store.cfg.vflip = val; }
      else if (strcmp(varName, "hmirror") == 0) { s->set_hmirror(s, val); store.cfg.hmirror = val; }
      xSemaphoreGive(camMutex);
      store.save();
    }
  }
  return httpd_resp_send(req, "OK", 2);
}

static esp_err_t actionHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  char query[128], cmd[32];
  String resp = "Comando desconhecido";
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
      httpd_query_key_value(query, "cmd", cmd, sizeof(cmd)) == ESP_OK) {
    if (strcmp(cmd, "run_ai") == 0) {
      reqRunAiNow = true;
      resp = "Inferencia IA disparada! Veja os cards e caixas no video.";
    } else if (strcmp(cmd, "detect_tg") == 0) {
      reqDetectChatId = true;
      resp = "Buscando seu Chat ID no Telegram (envie /start para o bot primeiro)...";
    } else if (strcmp(cmd, "test_tg") == 0) {
      reqTestTelegram = true;
      resp = "Envio de teste no Telegram solicitado! Confira o status em alguns segundos.";
    } else if (strcmp(cmd, "remount_sd") == 0) {
      reqRemountSd = true;
      resp = "Tentando montar o MicroSD novamente...";
    } else if (strcmp(cmd, "save_sd") == 0) {
      if (!storage.ready) resp = "Nenhum cartao MicroSD detectado na placa.";
      else { reqSaveSdNow = true; resp = "Captura manual no MicroSD solicitada!"; }
    } else if (strcmp(cmd, "rec_avi") == 0) {
      if (!storage.ready) resp = "Nenhum cartao MicroSD detectado na placa.";
      else if (avi.recording) resp = "Ja existe um clipe AVI sendo gravado.";
      else { reqRecordAvi = true; resp = "Gravando clipe AVI (" + String(store.cfg.aviDurationSec) + "s) no MicroSD..."; }
    }
  }
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, resp.c_str(), resp.length());
}

static esp_err_t sdListHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  String json = storage.listFilesJson(40);
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t sdDeleteHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  char query[192], rawPath[128];
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
      httpd_query_key_value(query, "path", rawPath, sizeof(rawPath)) != ESP_OK) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "path obrigatorio");
    return ESP_FAIL;
  }
  bool ok = storage.deleteFile(urlDecode(String(rawPath)));
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, ok ? "Arquivo removido!" : "Falha ao remover.", HTTPD_RESP_USE_STRLEN);
}

static esp_err_t sdClearHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  char query[96], folder[32];
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
      httpd_query_key_value(query, "folder", folder, sizeof(folder)) != ESP_OK) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "folder obrigatorio");
    return ESP_FAIL;
  }
  int n = storage.clearFolder(folder);
  String msg = "Removidos " + String(n) + " arquivo(s) de /" + String(folder) + ".";
  httpd_resp_set_type(req, "text/plain; charset=utf-8");
  return httpd_resp_send(req, msg.c_str(), msg.length());
}

static esp_err_t sdFileHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  if (!storage.ready) {
    httpd_resp_send_404(req);
    return ESP_FAIL;
  }
  char query[192], rawPath[128];
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
      httpd_query_key_value(query, "path", rawPath, sizeof(rawPath)) != ESP_OK) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "path obrigatorio");
    return ESP_FAIL;
  }
  String path = urlDecode(String(rawPath));
  if (!storage.isValidManagedPath(path)) {
    httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Acesso negado");
    return ESP_FAIL;
  }

  File f = SD_MMC.open(path.c_str(), FILE_READ);
  if (!f) {
    httpd_resp_send_404(req);
    return ESP_FAIL;
  }
  if (path.endsWith(".avi") || path.endsWith(".AVI")) {
    httpd_resp_set_type(req, "video/x-msvideo");
  } else {
    httpd_resp_set_type(req, "image/jpeg");
  }
  uint8_t buf[2048];
  while (f.available()) {
    size_t n = f.read(buf, sizeof(buf));
    if (httpd_resp_send_chunk(req, (const char *)buf, n) != ESP_OK) {
      f.close();
      return ESP_FAIL;
    }
  }
  f.close();
  return httpd_resp_send_chunk(req, NULL, 0);
}

// Stream MJPEG na porta 81 (protegido por streamKey quando webAuthEnabled=true)
#define PART_BOUNDARY "123456789000000000000987654321"
static const char *STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char *STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char *STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t *req) {
  if (store.cfg.webAuthEnabled) {
    char query[128], key[32];
    bool keyOk = (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
                  httpd_query_key_value(query, "key", key, sizeof(key)) == ESP_OK &&
                  String(key) == streamKey);
    if (!keyOk) {
      httpd_resp_set_status(req, "401 Unauthorized");
      httpd_resp_send(req, "Stream protegido. Acesse pelo Dashboard.", HTTPD_RESP_USE_STRLEN);
      return ESP_OK;
    }
  }

  esp_err_t res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  char partBuf[64];
  while (true) {
    size_t len = 0;
    uint8_t *jpg = grabJpegCopy(len);
    if (!jpg || len == 0) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    if (res == ESP_OK) {
      size_t hlen = snprintf(partBuf, sizeof(partBuf), STREAM_PART, (unsigned)len);
      res = httpd_resp_send_chunk(req, partBuf, hlen);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)jpg, len);
    }
    free(jpg);
    if (res != ESP_OK) break;
    vTaskDelay(pdMS_TO_TICKS(35));
  }
  return res;
}

static esp_err_t logsGetHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  String json = alertLog.toJson();
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t logsClearHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  alertLog.clear(storage.ready);
  return httpd_resp_send(req, "OK", 2);
}

static esp_err_t rebootHandler(httpd_req_t *req) {
  if (!checkAuth(req)) return ESP_OK;
  alertLog.add("SISTEMA", "Reinicio solicitado pela interface web.", "", storage.ready);
  httpd_resp_send(req, "Reiniciando...", 14);
  delay(400);
  ESP.restart();
  return ESP_OK;
}

static void startServers() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  cfg.ctrl_port = 32768;
  cfg.max_uri_handlers = 22;
  cfg.stack_size = 8192;
  cfg.recv_wait_timeout = 30;

  httpd_uri_t uris[] = {
    { "/",               HTTP_GET,  indexHandler,      NULL },
    { "/capture",        HTTP_GET,  captureHandler,    NULL },
    { "/api/status",     HTTP_GET,  statusHandler,     NULL },
    { "/api/config",     HTTP_GET,  getConfigHandler,  NULL },
    { "/api/config",     HTTP_POST, postConfigHandler, NULL },
    { "/api/arm",        HTTP_POST, armHandler,        NULL },
    { "/api/relay",      HTTP_POST, relayHandler,      NULL },
    { "/api/ota",        HTTP_POST, otaHandler,        NULL },
    { "/api/control",    HTTP_GET,  controlHandler,    NULL },
    { "/api/action",     HTTP_POST, actionHandler,     NULL },
    { "/api/sd",         HTTP_GET,  sdListHandler,     NULL },
    { "/api/sd/delete",  HTTP_POST, sdDeleteHandler,   NULL },
    { "/api/sd/clear",   HTTP_POST, sdClearHandler,    NULL },
    { "/api/logs",       HTTP_GET,  logsGetHandler,    NULL },
    { "/api/logs/clear", HTTP_POST, logsClearHandler,  NULL },
    { "/api/reboot",     HTTP_POST, rebootHandler,     NULL },
    { "/sd/file",        HTTP_GET,  sdFileHandler,     NULL },
  };

  if (httpd_start(&webHttpd, &cfg) == ESP_OK) {
    for (auto &u : uris) httpd_register_uri_handler(webHttpd, &u);
  }

  httpd_config_t sCfg = HTTPD_DEFAULT_CONFIG();
  sCfg.server_port = 81;
  sCfg.ctrl_port = 32769;
  sCfg.stack_size = 5120;
  httpd_uri_t streamUri = { "/stream", HTTP_GET, streamHandler, NULL };
  if (httpd_start(&streamHttpd, &sCfg) == ESP_OK) {
    httpd_register_uri_handler(streamHttpd, &streamUri);
  }
}

// ============================================================
// Setup & Loop
// ============================================================

static void printSummary() {
  String ip = apModeActive ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  Serial.println("\n==========================================");
  Serial.println("   S3-CAM SENTINELA IA v2.0 - PRONTO!");
  Serial.println("==========================================");
  Serial.printf("Camera OV2640 : %s\n", cameraReady ? "OK" : "ERRO");
  Serial.printf("IA PicoDet    : %s (limiar=%.2f)\n", vision.isAiReady() ? "OK" : "ERRO", store.cfg.aiScoreThr);
  Serial.printf("Modo Armado   : %s (Agenda=%s)\n", store.cfg.armed ? "SIM" : "NAO", store.cfg.scheduleEnabled ? "ON" : "OFF");
  Serial.printf("Zona ROI      : %s\n", store.cfg.roiEnabled ? "ATIVA" : "Tela inteira");
  Serial.printf("MicroSD       : %s (AVI=%s)\n", storage.ready ? "PRONTO" : "Ausente", store.cfg.aviEnabled ? "ON" : "OFF");
  Serial.printf("Saida Rele    : %s (GPIO %d)\n", store.cfg.relayEnabled ? "ATIVA" : "OFF", store.cfg.relayPin);
  Serial.printf("MQTT HA       : %s\n", store.cfg.mqttEnabled ? store.cfg.mqttHost.c_str() : "OFF");
  Serial.printf("PSRAM livre   : %u bytes | Heap: %u bytes\n", ESP.getFreePsram(), ESP.getFreeHeap());
  if (apModeActive) {
    Serial.printf("Modo AP SSID  : %s | Senha: %s\n", store.cfg.apSsid.c_str(), store.cfg.apPass.c_str());
  } else {
    Serial.printf("Wi-Fi STA     : %s\n", store.cfg.wifiSsid.c_str());
  }
  Serial.printf("Dashboard Web : http://%s/\n", ip.c_str());
  Serial.printf("Login Web     : %s (usuario: %s)\n", store.cfg.webAuthEnabled ? "ATIVO" : "Desativado", store.cfg.webUser.c_str());
  Serial.printf("Stream MJPEG  : http://%s:81/stream\n", ip.c_str());
  Serial.println("Comandos      : INFO | TEST_AI | SNAP_SD | REC_AVI | TEST_TG | RESET_CFG");
  Serial.println("==========================================\n");
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\nIniciando S3-CAM Sentinela IA v2.0...");

  camMutex = xSemaphoreCreateMutex();
  stateMutex = xSemaphoreCreateMutex();

  store.load();
  initStreamKey();
  setupRelayPin();
  cameraReady = initCamera();
  storage.init();
  alertLog.init(storage.ready);
  mqtt.setCallback(onMqttCommand);

  if (cameraReady) {
    vision.init(store.cfg.aiScoreThr);
  }

  // Conecta no Wi-Fi STA; se falhar em 15s, abre Access Point de fallback
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(store.cfg.wifiSsid.c_str(), store.cfg.wifiPass.c_str());
  Serial.printf("[WIFI] Conectando em '%s'", store.cfg.wifiSsid.c_str());
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    apModeActive = false;
    configTime(store.cfg.tzOffsetH * 3600, 0, "pool.ntp.org", "a.st1.ntp.br");
    alertLog.add("SISTEMA", "S3CamSentinela v2.0 iniciado no Wi-Fi " + store.cfg.wifiSsid +
                 " (" + WiFi.localIP().toString() + ").", "", storage.ready);
  } else {
    apModeActive = true;
    Serial.println("[WIFI] Nao conectou; iniciando Access Point de fallback...");
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(store.cfg.apSsid.c_str(), store.cfg.apPass.c_str());
    delay(200);
    alertLog.add("SISTEMA", "Camera iniciada em modo Access Point (" + store.cfg.apSsid + ").", "", storage.ready);
  }

  startServers();

  // Task de Visao + IA no Core 0 com stack de 16 KB (esp-dl + TLS Telegram + AVI)
  xTaskCreatePinnedToCore(visionTask, "visionTask", 16384, NULL, 1, NULL, 0);

  printSummary();
}

void loop() {
  tickRelayTimer();

  // Gerenciamento MQTT Home Assistant (no Core 1, nao bloqueia a IA)
  if (!apModeActive && WiFi.status() == WL_CONNECTED) {
    if (reqMqttReconnect) {
      reqMqttReconnect = false;
      mqtt.disconnect();
      lastMqttTryMs = 0;
    }
    if (store.cfg.mqttEnabled && store.cfg.mqttHost.length() > 0) {
      if (!mqtt.isConnected()) {
        if (lastMqttTryMs == 0 || millis() - lastMqttTryMs >= 15000) {
          lastMqttTryMs = millis();
          if (mqtt.connectAndDiscover(store.cfg.mqttHost, store.cfg.mqttPort,
                                      store.cfg.mqttUser, store.cfg.mqttPass,
                                      store.cfg.mqttPrefix, WiFi.localIP().toString())) {
            alertLog.add("MQTT", "Conectado ao Home Assistant (" + store.cfg.mqttHost + ").", "", storage.ready);
            reqMqttPublishNow = true;
          }
        }
      } else {
        mqtt.loop();
        if (reqMqttPublishNow || (millis() - lastMqttPubMs >= 3000)) {
          reqMqttPublishNow = false;
          lastMqttPubMs = millis();
          VisionResult snap;
          if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            snap = lastVision;
            xSemaphoreGive(stateMutex);
          }
          mqtt.publishState(snap.personCount > 0, snap.motionDetected, snap.personCount,
                            snap.bestScore, store.cfg.armed, isEffectiveArmed(),
                            relayActiveState, storage.freeMB);
        }
      }
    } else if (mqtt.isConnected()) {
      mqtt.disconnect();
      mqtt.lastStatus = "Desativado";
    }
  }

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toUpperCase();
    if (cmd == "INFO") {
      printSummary();
    } else if (cmd == "TEST_AI") {
      reqRunAiNow = true;
    } else if (cmd == "SNAP_SD") {
      reqSaveSdNow = true;
    } else if (cmd == "REC_AVI") {
      reqRecordAvi = true;
    } else if (cmd == "TEST_TG") {
      reqTestTelegram = true;
    } else if (cmd == "RESET_CFG") {
      store.reset();
      Serial.println("[CFG] Configuracoes restauradas! Reiniciando...");
      delay(500);
      ESP.restart();
    }
  }
  delay(20);
}
