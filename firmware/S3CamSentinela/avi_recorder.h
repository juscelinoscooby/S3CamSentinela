#pragma once
#include <Arduino.h>
#include <vector>
#include "SD_MMC.h"
#include "FS.h"

// ============================================================
// Gravador leve de Clipes Curtos AVI (MJPEG) no MicroSD
// Gera arquivos .avi padrao RIFF compativeis com VLC / Windows
// ============================================================

class AviRecorder {
public:
  bool recording = false;

  static void putU32(uint8_t *p, uint32_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF;
    p[3] = (v >> 24) & 0xFF;
  }

  static void putU16(uint8_t *p, uint16_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
  }

  static void writeU32(File &f, uint32_t v) {
    uint8_t b[4];
    putU32(b, v);
    f.write(b, 4);
  }

  bool begin(const String &path, uint16_t width, uint16_t height, uint32_t fps = 6) {
    if (recording) return false;
    file = SD_MMC.open(path.c_str(), FILE_WRITE);
    if (!file) return false;

    w = width;
    h = height;
    targetFps = fps ? fps : 6;
    frameCount = 0;
    moviDataBytes = 0;
    offsets.clear();
    sizes.clear();

    // Reserva 224 bytes para o cabecalho RIFF/AVI (preenchido no end())
    uint8_t zeros[224];
    memset(zeros, 0, sizeof(zeros));
    file.write(zeros, sizeof(zeros));
    recording = true;
    return true;
  }

  bool addFrame(const uint8_t *jpg, size_t len) {
    if (!recording || !jpg || len == 0) return false;
    uint32_t pad = (len & 1) ? 1 : 0;
    uint32_t offset = 4 + moviDataBytes; // relativo ao inicio de "movi"
    offsets.push_back(offset);
    sizes.push_back((uint32_t)len);

    file.write((const uint8_t *)"00dc", 4);
    writeU32(file, (uint32_t)len);
    size_t written = file.write(jpg, len);
    if (pad) {
      uint8_t z = 0;
      file.write(&z, 1);
    }
    if (written != len) return false;

    moviDataBytes += 8 + (uint32_t)len + pad;
    frameCount++;
    return true;
  }

  uint32_t finish(uint32_t actualDurationMs) {
    if (!recording) return 0;
    recording = false;

    // Escreve indice idx1 no final para seek perfeito no VLC/Windows
    uint32_t idxBytes = frameCount * 16;
    file.write((const uint8_t *)"idx1", 4);
    writeU32(file, idxBytes);
    for (uint32_t i = 0; i < frameCount; i++) {
      file.write((const uint8_t *)"00dc", 4);
      writeU32(file, 0x10); // AVIIF_KEYFRAME
      writeU32(file, offsets[i]);
      writeU32(file, sizes[i]);
    }

    uint32_t fileSize = (uint32_t)file.size();
    uint32_t fps = targetFps;
    if (actualDurationMs >= 500 && frameCount > 1) {
      fps = max(1UL, (unsigned long)((frameCount * 1000UL) / actualDurationMs));
    }
    uint32_t usecPerFrame = 1000000UL / fps;

    // Monta cabecalho RIFF/AVI exato de 224 bytes
    uint8_t hdr[224];
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr + 0,  "RIFF", 4); putU32(hdr + 4,  fileSize - 8);
    memcpy(hdr + 8,  "AVI ", 4);
    memcpy(hdr + 12, "LIST", 4); putU32(hdr + 16, 192);
    memcpy(hdr + 20, "hdrl", 4);

    // avih (64 bytes: 24..87)
    memcpy(hdr + 24, "avih", 4); putU32(hdr + 28, 56);
    putU32(hdr + 32, usecPerFrame);
    putU32(hdr + 36, 100000);       // max bytes/sec
    putU32(hdr + 44, 0x10);         // AVIF_HASINDEX
    putU32(hdr + 48, frameCount);
    putU32(hdr + 56, 1);            // 1 stream
    putU32(hdr + 64, w);
    putU32(hdr + 68, h);

    // strl (124 bytes: 88..211)
    memcpy(hdr + 88, "LIST", 4); putU32(hdr + 92, 116);
    memcpy(hdr + 96, "strl", 4);

    // strh (64 bytes: 100..163)
    memcpy(hdr + 100, "strh", 4); putU32(hdr + 104, 56);
    memcpy(hdr + 108, "vids", 4);
    memcpy(hdr + 112, "MJPG", 4);
    putU32(hdr + 128, 1);           // scale
    putU32(hdr + 132, fps);         // rate
    putU32(hdr + 140, frameCount);  // length

    // strf / BITMAPINFOHEADER (48 bytes: 164..211)
    memcpy(hdr + 164, "strf", 4); putU32(hdr + 168, 40);
    putU32(hdr + 172, 40);
    putU32(hdr + 176, w);
    putU32(hdr + 180, h);
    putU16(hdr + 184, 1);           // planes
    putU16(hdr + 186, 24);          // bpp
    memcpy(hdr + 188, "MJPG", 4);
    putU32(hdr + 192, (uint32_t)w * h * 3);

    // LIST movi (12 bytes: 212..223)
    memcpy(hdr + 212, "LIST", 4); putU32(hdr + 216, 4 + moviDataBytes);
    memcpy(hdr + 220, "movi", 4);

    file.seek(0);
    file.write(hdr, sizeof(hdr));
    file.close();
    return frameCount;
  }

private:
  File file;
  uint16_t w = 640, h = 480;
  uint32_t targetFps = 6;
  uint32_t frameCount = 0;
  uint32_t moviDataBytes = 0;
  std::vector<uint32_t> offsets;
  std::vector<uint32_t> sizes;
};
