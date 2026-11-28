#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

// ============================================================
// Cliente Telegram leve (sendPhoto + auto-deteccao de Chat ID)
// Zero bibliotecas externas necessarias!
// ============================================================

class TelegramNotifier {
public:
  String lastResult = "Nenhum envio ainda";
  uint32_t sentCount = 0;

  // Extrai "description":"..." da resposta JSON de erro do Telegram
  static String extractDesc(const String &body) {
    int idx = body.indexOf("\"description\":\"");
    if (idx < 0) return "";
    idx += 15;
    int end = body.indexOf('"', idx);
    if (end < 0) return "";
    return body.substring(idx, end);
  }

  // Detecta automaticamente o Chat ID da ultima mensagem enviada ao bot (getUpdates)
  String detectChatId(const String &botToken) {
    if (WiFi.status() != WL_CONNECTED) {
      lastResult = "Erro: Wi-Fi desconectado";
      return "";
    }
    if (botToken.length() < 10) {
      lastResult = "Erro: Salve o Bot Token primeiro";
      return "";
    }

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(12000);
    if (!client.connect("api.telegram.org", 443)) {
      lastResult = "Erro: Sem conexao com api.telegram.org";
      return "";
    }

    String req = "GET /bot" + botToken + "/getUpdates?limit=5 HTTP/1.1\r\n";
    req += "Host: api.telegram.org\r\n";
    req += "Connection: close\r\n\r\n";
    client.print(req);

    String resp;
    unsigned long t0 = millis();
    while (client.connected() && millis() - t0 < 10000) {
      while (client.available()) {
        if (resp.length() < 4096) resp += (char)client.read();
        else client.read();
      }
      delay(10);
    }
    client.stop();

    // Procura o ultimo "chat":{"id":<numero>
    int pos = resp.lastIndexOf("\"chat\":{\"id\":");
    if (pos < 0) {
      lastResult = "Nenhuma mensagem recebida no bot. Envie /start para ele no Telegram e tente de novo!";
      return "";
    }
    pos += 13;
    int end = pos;
    while (end < (int)resp.length() && (isDigit(resp[end]) || resp[end] == '-')) end++;
    String chatId = resp.substring(pos, end);
    if (chatId.length() > 0) {
      lastResult = "Chat ID detectado e salvo: " + chatId;
      Serial.println("[TG] " + lastResult);
    }
    return chatId;
  }

  bool sendPhoto(const String &botToken, const String &chatId,
                 const uint8_t *jpgData, size_t jpgLen, const String &caption) {
    if (WiFi.status() != WL_CONNECTED) {
      lastResult = "Erro: Wi-Fi desconectado";
      return false;
    }
    if (botToken.length() < 10 || chatId.length() < 3) {
      lastResult = "Erro: Token ou Chat ID nao configurado";
      return false;
    }
    // Verifica se o usuario colocou o proprio ID do bot como Chat ID
    int colon = botToken.indexOf(':');
    if (colon > 0 && chatId == botToken.substring(0, colon)) {
      lastResult = "Erro: Chat ID igual ao ID do Bot! Use seu Chat ID pessoal (envie /start ao bot e clique em Detectar Chat ID).";
      Serial.println("[TG] " + lastResult);
      return false;
    }
    if (!jpgData || jpgLen == 0) {
      lastResult = "Erro: Foto vazia";
      return false;
    }

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(15000);

    if (!client.connect("api.telegram.org", 443)) {
      lastResult = "Erro: Falha ao conectar em api.telegram.org";
      Serial.println("[TG] " + lastResult);
      return false;
    }

    const String boundary = "----S3CamSentinelaBoundary7MA4YWxk";

    String head = "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n";
    head += chatId + "\r\n";

    head += "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"caption\"\r\n\r\n";
    head += caption + "\r\n";

    head += "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"photo\"; filename=\"sentinela.jpg\"\r\n";
    head += "Content-Type: image/jpeg\r\n\r\n";

    String tail = "\r\n--" + boundary + "--\r\n";
    size_t totalLen = head.length() + jpgLen + tail.length();

    String req = "POST /bot" + botToken + "/sendPhoto HTTP/1.1\r\n";
    req += "Host: api.telegram.org\r\n";
    req += "Content-Type: multipart/form-data; boundary=" + boundary + "\r\n";
    req += "Content-Length: " + String(totalLen) + "\r\n";
    req += "Connection: close\r\n\r\n";

    client.print(req);
    client.print(head);

    size_t sent = 0;
    while (sent < jpgLen) {
      size_t chunk = jpgLen - sent;
      if (chunk > 2048) chunk = 2048;
      size_t w = client.write(jpgData + sent, chunk);
      if (w == 0) break;
      sent += w;
      delay(1);
    }
    client.print(tail);

    unsigned long t0 = millis();
    String statusLine = "";
    String body = "";
    bool headersDone = false;
    while (client.connected() && millis() - t0 < 12000) {
      while (client.available()) {
        if (!headersDone) {
          String line = client.readStringUntil('\n');
          line.trim();
          if (statusLine.length() == 0 && line.startsWith("HTTP/")) statusLine = line;
          if (line.length() == 0) headersDone = true;
        } else {
          if (body.length() < 512) body += (char)client.read();
          else client.read();
        }
      }
      if (headersDone && body.length() > 0 && !client.available()) break;
      delay(10);
    }
    client.stop();

    bool ok = (statusLine.indexOf("200 OK") >= 0);
    if (ok) {
      sentCount++;
      lastResult = "OK (" + statusLine + ")";
      Serial.println("[TG] Foto enviada com sucesso!");
    } else {
      String desc = extractDesc(body);
      lastResult = "Falha (" + (statusLine.length() ? statusLine : String("timeout")) +
                   (desc.length() ? (": " + desc) : "") + ")";
      Serial.println("[TG] " + lastResult);
    }
    return ok;
  }
};
