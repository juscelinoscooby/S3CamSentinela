#pragma once
#include <Arduino.h>
#include <vector>
#include <time.h>
#include "SD_MMC.h"

// ============================================================
// Log de Alertas e Eventos (RAM ring buffer + persistencia SD)
// Armazena Data/Hora (dd/mm/yyyy HH:MM:SS), tipo, detalhe e foto
// ============================================================

struct AlertEntry {
  String datetime;
  String type;      // PESSOA, TELEGRAM, SD, SISTEMA
  String detail;
  String photoPath; // opcional: /eventos/...jpg
};

class AlertLogger {
public:
  static constexpr size_t MAX_ENTRIES = 80;
  static constexpr const char *LOG_PATH = "/eventos/alertas.log";

  String currentDateTime() const {
    struct tm t;
    char buf[32];
    if (getLocalTime(&t, 10)) {
      snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d:%02d",
               t.tm_mday, t.tm_mon + 1, t.tm_year + 1900,
               t.tm_hour, t.tm_min, t.tm_sec);
      return String(buf);
    }
    unsigned long s = millis() / 1000;
    snprintf(buf, sizeof(buf), "Boot +%02lu:%02lu:%02lu", s / 3600, (s % 3600) / 60, s % 60);
    return String(buf);
  }

  void init(bool sdReady) {
    mutex = xSemaphoreCreateMutex();
    if (sdReady) loadFromSd();
  }

  void add(const String &type, const String &detail, const String &photoPath = "", bool persistSd = true) {
    AlertEntry e;
    e.datetime  = currentDateTime();
    e.type      = type;
    e.detail    = detail;
    e.photoPath = photoPath;

    if (mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
      entries.push_back(e);
      if (entries.size() > MAX_ENTRIES) {
        entries.erase(entries.begin());
      }
      xSemaphoreGive(mutex);
    }

    if (persistSd && SD_MMC.cardType() != CARD_NONE) {
      File f = SD_MMC.open(LOG_PATH, FILE_APPEND);
      if (f) {
        String cleanDetail = detail;
        cleanDetail.replace('|', '/');
        cleanDetail.replace('\n', ' ');
        cleanDetail.replace('\r', ' ');
        f.printf("%s|%s|%s|%s\n", e.datetime.c_str(), e.type.c_str(), cleanDetail.c_str(), e.photoPath.c_str());
        f.close();
      }
    }
  }

  void clear(bool sdReady) {
    if (mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
      entries.clear();
      xSemaphoreGive(mutex);
    }
    if (sdReady) {
      SD_MMC.remove(LOG_PATH);
    }
    add("SISTEMA", "Historico de alertas limpo pelo usuario.", "", sdReady);
  }

  String toJson() {
    String json = "[";
    if (mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
      // Mais recentes primeiro
      bool first = true;
      for (int i = (int)entries.size() - 1; i >= 0; i--) {
        const auto &e = entries[i];
        if (!first) json += ",";
        first = false;
        json += "{\"dt\":\"" + esc(e.datetime) + "\",";
        json += "\"type\":\"" + esc(e.type) + "\",";
        json += "\"detail\":\"" + esc(e.detail) + "\",";
        json += "\"photo\":\"" + esc(e.photoPath) + "\"}";
      }
      xSemaphoreGive(mutex);
    }
    json += "]";
    return json;
  }

private:
  SemaphoreHandle_t mutex = nullptr;
  std::vector<AlertEntry> entries;

  static String esc(const String &s) {
    String out;
    out.reserve(s.length() + 4);
    for (size_t i = 0; i < s.length(); i++) {
      char c = s[i];
      if (c == '"') out += "\\\"";
      else if (c == '\\') out += "\\\\";
      else if (c == '\n') out += " ";
      else if (c == '\r') continue;
      else out += c;
    }
    return out;
  }

  void loadFromSd() {
    File f = SD_MMC.open(LOG_PATH, FILE_READ);
    if (!f) return;
    // Se o arquivo cresceu muito, le apenas os ultimos ~12 KB
    size_t sz = f.size();
    if (sz > 12288) {
      f.seek(sz - 12288);
      f.readStringUntil('\n'); // descarta linha parcial
    }
    while (f.available()) {
      String line = f.readStringUntil('\n');
      line.trim();
      if (line.length() < 6) continue;
      int p1 = line.indexOf('|');
      int p2 = (p1 >= 0) ? line.indexOf('|', p1 + 1) : -1;
      int p3 = (p2 >= 0) ? line.indexOf('|', p2 + 1) : -1;
      if (p1 > 0 && p2 > p1 && p3 > p2) {
        AlertEntry e;
        e.datetime  = line.substring(0, p1);
        e.type      = line.substring(p1 + 1, p2);
        e.detail    = line.substring(p2 + 1, p3);
        e.photoPath = line.substring(p3 + 1);
        entries.push_back(e);
        if (entries.size() > MAX_ENTRIES) entries.erase(entries.begin());
      }
    }
    f.close();
    Serial.printf("[LOG] Carregados %u registro(s) de alertas do MicroSD.\n", (unsigned)entries.size());
  }
};
