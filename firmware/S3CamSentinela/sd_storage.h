#pragma once
#include <Arduino.h>
#include <vector>
#include <algorithm>
#include "SD_MMC.h"
#include "FS.h"
#include "board_pins.h"
#include <time.h>

// ============================================================
// Gerenciador do Cartao MicroSD (SD_MMC 1-bit nos pinos 38/39/40)
// Inclui rotacao automatica (FIFO) para nunca encher o cartao!
// ============================================================

class SdStorage {
public:
  bool ready = false;
  uint64_t totalMB = 0;
  uint64_t usedMB = 0;
  uint64_t freeMB = 0;
  uint32_t savedEvents = 0;
  uint32_t savedTimelapse = 0;
  uint32_t prunedCount = 0;
  String lastSavedPath = "";
  String statusMsg = "Nao inicializado";

  bool init() {
    SD_MMC.end();
    ready = false;

    pinMode(SD_MMC_CMD_PIN, INPUT_PULLUP);
    pinMode(SD_MMC_D0_PIN, INPUT_PULLUP);
    delay(20);

    SD_MMC.setPins(SD_MMC_CLK_PIN, SD_MMC_CMD_PIN, SD_MMC_D0_PIN);

    const int freqs[] = { 20000, 10000, 4000 };
    bool mounted = false;
    int usedFreq = 0;
    for (int f : freqs) {
      Serial.printf("[SD] Tentando montar MicroSD (SD_MMC 1-bit @ %d kHz)...\n", f);
      if (SD_MMC.begin("/sdcard", true, false, f)) {
        mounted = true;
        usedFreq = f;
        break;
      }
      SD_MMC.end();
      delay(50);
    }

    if (!mounted || SD_MMC.cardType() == CARD_NONE) {
      Serial.println("[SD] Falha ao montar MicroSD (verifique formato FAT32 e encaixe).");
      statusMsg = "Falha ao montar (verifique formato FAT32)";
      ready = false;
      return false;
    }

    ready = true;
    SD_MMC.mkdir("/eventos");
    SD_MMC.mkdir("/timelapse");
    refreshStats();
    statusMsg = "OK (" + String((unsigned long)freeMB) + " MB livres @ " + String(usedFreq / 1000) + "MHz)";
    Serial.printf("[SD] MicroSD pronto! Total=%llu MB | Usado=%llu MB | Livre=%llu MB\n", totalMB, usedMB, freeMB);
    return true;
  }

  void refreshStats() {
    if (!ready) return;
    totalMB = SD_MMC.totalBytes() / (1024ULL * 1024ULL);
    usedMB  = SD_MMC.usedBytes()  / (1024ULL * 1024ULL);
    freeMB  = (totalMB > usedMB) ? (totalMB - usedMB) : 0;
    statusMsg = "OK (" + String((unsigned long)freeMB) + " MB livres)";
  }

  bool isValidManagedPath(const String &path) const {
    if (path.indexOf("..") >= 0) return false;
    return path.startsWith("/eventos/") || path.startsWith("/timelapse/");
  }

  static bool isMediaFile(const String &n) {
    return n.endsWith(".jpg") || n.endsWith(".JPG") || n.endsWith(".avi") || n.endsWith(".AVI");
  }

  bool deleteFile(const String &path) {
    if (!ready || !isValidManagedPath(path)) return false;
    bool ok = SD_MMC.remove(path.c_str());
    if (ok) {
      refreshStats();
      Serial.printf("[SD] Arquivo removido: %s\n", path.c_str());
    }
    return ok;
  }

  int clearFolder(const char *folder) {
    if (!ready) return 0;
    String dirPath = String("/") + folder;
    if (dirPath != "/eventos" && dirPath != "/timelapse") return 0;

    std::vector<String> names;
    File root = SD_MMC.open(dirPath.c_str());
    if (!root || !root.isDirectory()) return 0;
    File f = root.openNextFile();
    while (f) {
      if (!f.isDirectory()) {
        String n = String(f.name());
        if (isMediaFile(n)) {
          names.push_back(n.startsWith("/") ? n : (dirPath + "/" + n));
        }
      }
      f = root.openNextFile();
    }
    root.close();

    int removed = 0;
    for (const auto &p : names) {
      if (SD_MMC.remove(p.c_str())) removed++;
    }
    refreshStats();
    Serial.printf("[SD] Pasta %s limpa (%d arquivos removidos).\n", dirPath.c_str(), removed);
    return removed;
  }

  // Rotacao automatica FIFO: apaga as fotos mais antigas se passar do limite ou faltar espaco livre
  int enforceRetention(const char *folder, int maxFilesPerDir, int minFreeMB) {
    if (!ready) return 0;
    refreshStats();

    String dirPath = String("/") + folder;
    std::vector<String> files;
    File root = SD_MMC.open(dirPath.c_str());
    if (!root || !root.isDirectory()) return 0;
    File f = root.openNextFile();
    while (f) {
      if (!f.isDirectory()) {
        String n = String(f.name());
        if (isMediaFile(n)) {
          files.push_back(n.startsWith("/") ? n : (dirPath + "/" + n));
        }
      }
      f = root.openNextFile();
    }
    root.close();

    // Ordem alfabetica = mais antigas primeiro (ex: pessoa_20261127_150001.jpg)
    std::sort(files.begin(), files.end());

    int deleted = 0;
    size_t idx = 0;
    while (idx < files.size() &&
           (((int)(files.size() - idx) >= maxFilesPerDir) || ((int)freeMB < minFreeMB))) {
      if (SD_MMC.remove(files[idx].c_str())) {
        deleted++;
        prunedCount++;
      }
      idx++;
      if ((deleted % 5) == 0) refreshStats();
    }
    if (deleted > 0) {
      refreshStats();
      Serial.printf("[SD] Rotacao automatica em %s: %d foto(s) antiga(s) removida(s) | Livre=%llu MB\n",
                    dirPath.c_str(), deleted, freeMB);
    }
    return deleted;
  }

  String makeFilename(const char *folder, const char *prefix, const char *ext = "jpg") {
    struct tm timeinfo;
    char buf[64];
    if (getLocalTime(&timeinfo, 10)) {
      snprintf(buf, sizeof(buf), "/%s/%s_%04d%02d%02d_%02d%02d%02d.%s",
               folder, prefix,
               timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
               timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec, ext);
    } else {
      snprintf(buf, sizeof(buf), "/%s/%s_%08lu.%s", folder, prefix, (unsigned long)(millis() / 1000), ext);
    }
    return String(buf);
  }

  String saveJpeg(const char *folder, const char *prefix, const uint8_t *data, size_t len,
                  int maxFilesPerDir = 300, int minFreeMB = 500) {
    if (!ready || !data || len == 0) return "";
    enforceRetention(folder, maxFilesPerDir, minFreeMB);

    String path = makeFilename(folder, prefix);
    File f = SD_MMC.open(path.c_str(), FILE_WRITE);
    if (!f) {
      Serial.printf("[SD] Falha ao gravar %s\n", path.c_str());
      return "";
    }
    size_t written = f.write(data, len);
    f.close();
    if (written != len) {
      Serial.printf("[SD] Gravacao incompleta: %u/%u bytes\n", (unsigned)written, (unsigned)len);
      return "";
    }
    lastSavedPath = path;
    if (strcmp(folder, "eventos") == 0) savedEvents++;
    else savedTimelapse++;
    refreshStats();
    Serial.printf("[SD] Foto salva: %s (%u bytes)\n", path.c_str(), (unsigned)len);
    return path;
  }

  // Lista as fotos mais recentes primeiro em JSON
  String listFilesJson(int maxItems = 30) {
    if (!ready) return "[]";
    struct Entry { String path; size_t size; };
    std::vector<Entry> all;
    const char *dirs[2] = { "/eventos", "/timelapse" };

    for (int d = 0; d < 2; d++) {
      File root = SD_MMC.open(dirs[d]);
      if (!root || !root.isDirectory()) continue;
      File file = root.openNextFile();
      while (file) {
        if (!file.isDirectory()) {
          String fname = String(file.name());
          if (isMediaFile(fname)) {
            String fullPath = fname.startsWith("/") ? fname : (String(dirs[d]) + "/" + fname);
            all.push_back({ fullPath, (size_t)file.size() });
          }
        }
        file = root.openNextFile();
      }
      root.close();
    }

    // Ordena mais recentes primeiro
    std::sort(all.begin(), all.end(), [](const Entry &a, const Entry &b) {
      return a.path > b.path;
    });

    String json = "[";
    int n = min((int)all.size(), maxItems);
    for (int i = 0; i < n; i++) {
      if (i > 0) json += ",";
      json += "{\"path\":\"" + all[i].path + "\",\"size\":" + String((unsigned)all[i].size) + "}";
    }
    json += "]";
    return json;
  }
};
