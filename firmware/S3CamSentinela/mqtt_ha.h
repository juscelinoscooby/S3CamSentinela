#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <vector>

// ============================================================
// Cliente MQTT 3.1.1 leve com Home Assistant MQTT Discovery
// Zero bibliotecas externas (usa apenas WiFiClient nativo!)
// ============================================================

typedef void (*MqttCommandCb)(const String &topic, const String &payload);

class HaMqttClient {
public:
  bool connected = false;
  String lastStatus = "Desativado";

  void setCallback(MqttCommandCb cb) { callback = cb; }

  bool isConnected() {
    if (connected && !client.connected()) {
      connected = false;
      lastStatus = "Desconectado";
    }
    return connected;
  }

  void disconnect() {
    if (client.connected()) {
      uint8_t disc[2] = { 0xE0, 0x00 };
      client.write(disc, 2);
      client.stop();
    }
    connected = false;
  }

  bool connectAndDiscover(const String &host, int port, const String &user,
                          const String &pass, const String &prefix, const String &ip) {
    if (WiFi.status() != WL_CONNECTED || host.length() == 0) {
      lastStatus = "Sem Wi-Fi ou broker nao configurado";
      return false;
    }

    disconnect();
    client.setTimeout(3000);
    if (!client.connect(host.c_str(), port)) {
      lastStatus = "Falha TCP ao conectar em " + host + ":" + String(port);
      return false;
    }

    baseTopic = prefix.length() ? prefix : String("s3cam_sentinela");
    String clientId = "s3cam_" + String((uint32_t)ESP.getEfuseMac(), HEX);
    String willTopic = baseTopic + "/availability";
    String willMsg = "offline";

    // Monta pacote MQTT 3.1.1 CONNECT
    std::vector<uint8_t> vh;
    pushStr(vh, "MQTT");
    vh.push_back(4); // Protocol level 4 (3.1.1)
    uint8_t flags = 0x02 | 0x04 | 0x20; // CleanSession + WillFlag + WillRetain
    if (user.length() > 0) flags |= 0x80;
    if (pass.length() > 0) flags |= 0x40;
    vh.push_back(flags);
    vh.push_back(0x00);
    vh.push_back(60); // Keepalive 60s

    pushStr(vh, clientId);
    pushStr(vh, willTopic);
    pushStr(vh, willMsg);
    if (user.length() > 0) pushStr(vh, user);
    if (pass.length() > 0) pushStr(vh, pass);

    if (!writePacket(0x10, vh)) {
      client.stop();
      lastStatus = "Erro ao enviar CONNECT";
      return false;
    }

    // Aguarda CONNACK (4 bytes: 0x20 0x02 flags rc)
    unsigned long t0 = millis();
    while (client.available() < 4 && millis() - t0 < 3000) delay(10);
    if (client.available() < 4) {
      client.stop();
      lastStatus = "Timeout CONNACK";
      return false;
    }
    uint8_t ack[4];
    client.readBytes(ack, 4);
    if (ack[0] != 0x20 || ack[3] != 0x00) {
      client.stop();
      lastStatus = "Broker recusou login (rc=" + String(ack[3]) + ")";
      return false;
    }

    connected = true;
    lastPingMs = millis();
    lastStatus = "Conectado (" + host + ")";
    Serial.println("[MQTT] Conectado ao broker " + host);

    // Publica disponibilidade + Home Assistant MQTT Discovery
    publish(willTopic, "online", true);
    publishDiscovery(ip);

    // Assina topicos de comando do Home Assistant
    subscribe(baseTopic + "/armed/set");
    subscribe(baseTopic + "/relay/set");
    return true;
  }

  bool publish(const String &topic, const String &payload, bool retain = false) {
    if (!isConnected()) return false;
    std::vector<uint8_t> body;
    pushStr(body, topic);
    for (size_t i = 0; i < payload.length(); i++) body.push_back((uint8_t)payload[i]);
    uint8_t hdr = 0x30 | (retain ? 0x01 : 0x00);
    return writePacket(hdr, body);
  }

  bool subscribe(const String &topic) {
    if (!isConnected()) return false;
    packetId++;
    std::vector<uint8_t> body;
    body.push_back((packetId >> 8) & 0xFF);
    body.push_back(packetId & 0xFF);
    pushStr(body, topic);
    body.push_back(0x00); // QoS 0
    return writePacket(0x82, body);
  }

  void publishState(bool person, bool motion, int personCount, float score,
                    bool armed, bool effectiveArmed, bool relayOn, uint64_t sdFreeMB) {
    if (!isConnected()) return;
    publish(baseTopic + "/person", person ? "ON" : "OFF", false);
    publish(baseTopic + "/motion", motion ? "ON" : "OFF", false);
    publish(baseTopic + "/person_count", String(personCount), false);
    publish(baseTopic + "/confidence", String((int)(score * 100)), false);
    publish(baseTopic + "/armed/state", armed ? "ON" : "OFF", true);
    publish(baseTopic + "/effective_armed", effectiveArmed ? "ON" : "OFF", false);
    publish(baseTopic + "/relay/state", relayOn ? "ON" : "OFF", true);
    publish(baseTopic + "/sd_free_mb", String((unsigned long)sdFreeMB), false);
  }

  void loop() {
    if (!isConnected()) return;

    // Keepalive PINGREQ a cada 25s
    if (millis() - lastPingMs >= 25000) {
      lastPingMs = millis();
      uint8_t ping[2] = { 0xC0, 0x00 };
      client.write(ping, 2);
    }

    // Processa pacotes PUBLISH recebidos do broker
    while (client.available() >= 2) {
      uint8_t hdr = client.read();
      uint32_t remLen = readVarInt();
      uint8_t ptype = hdr & 0xF0;

      if (ptype == 0x30 && remLen > 2 && remLen < 512) {
        std::vector<uint8_t> buf(remLen);
        size_t got = client.readBytes(buf.data(), remLen);
        if (got == remLen) {
          uint16_t tlen = ((uint16_t)buf[0] << 8) | buf[1];
          if (2 + tlen <= remLen) {
            String topic;
            topic.reserve(tlen);
            for (uint16_t i = 0; i < tlen; i++) topic += (char)buf[2 + i];
            size_t pos = 2 + tlen;
            if ((hdr & 0x06) != 0 && pos + 2 <= remLen) pos += 2; // QoS > 0 packet id
            String payload;
            payload.reserve(remLen - pos);
            for (size_t i = pos; i < remLen; i++) payload += (char)buf[i];
            if (callback) callback(topic, payload);
          }
        }
      } else {
        // Descarta outros pacotes (PINGRESP, SUBACK, etc.)
        for (uint32_t i = 0; i < remLen; i++) {
          unsigned long t0 = millis();
          while (!client.available() && millis() - t0 < 200) delay(1);
          if (client.available()) client.read();
        }
      }
    }
  }

private:
  WiFiClient client;
  String baseTopic = "s3cam_sentinela";
  uint16_t packetId = 1;
  unsigned long lastPingMs = 0;
  MqttCommandCb callback = nullptr;

  static void pushStr(std::vector<uint8_t> &v, const String &s) {
    uint16_t len = s.length();
    v.push_back((len >> 8) & 0xFF);
    v.push_back(len & 0xFF);
    for (uint16_t i = 0; i < len; i++) v.push_back((uint8_t)s[i]);
  }

  bool writePacket(uint8_t hdr, const std::vector<uint8_t> &body) {
    uint8_t head[5];
    int hlen = 0;
    head[hlen++] = hdr;
    uint32_t x = body.size();
    do {
      uint8_t b = x & 0x7F;
      x >>= 7;
      if (x > 0) b |= 0x80;
      head[hlen++] = b;
    } while (x > 0 && hlen < 5);

    if (client.write(head, hlen) != (size_t)hlen) return false;
    if (!body.empty() && client.write(body.data(), body.size()) != body.size()) return false;
    return true;
  }

  uint32_t readVarInt() {
    uint32_t mult = 1, val = 0;
    for (int i = 0; i < 4; i++) {
      unsigned long t0 = millis();
      while (!client.available() && millis() - t0 < 300) delay(1);
      if (!client.available()) break;
      uint8_t b = client.read();
      val += (uint32_t)(b & 0x7F) * mult;
      if ((b & 0x80) == 0) break;
      mult <<= 7;
    }
    return val;
  }

  void publishDiscovery(const String &ip) {
    String dev = "\"dev\":{\"ids\":[\"" + baseTopic + "\"],\"name\":\"S3-CAM Sentinela\",\"mf\":\"Juscelino\",\"mdl\":\"ESP32-S3-CAM OV2640\",\"cu\":\"http://" + ip + "/\"}";
    String avail = "\"avty_t\":\"" + baseTopic + "/availability\"";

    publish("homeassistant/binary_sensor/" + baseTopic + "_person/config",
            "{\"name\":\"Pessoa Detectada\",\"uniq_id\":\"" + baseTopic + "_person\",\"dev_cla\":\"occupancy\",\"stat_t\":\"" + baseTopic + "/person\"," + avail + "," + dev + "}", true);

    publish("homeassistant/binary_sensor/" + baseTopic + "_motion/config",
            "{\"name\":\"Movimento\",\"uniq_id\":\"" + baseTopic + "_motion\",\"dev_cla\":\"motion\",\"stat_t\":\"" + baseTopic + "/motion\"," + avail + "," + dev + "}", true);

    publish("homeassistant/switch/" + baseTopic + "_armed/config",
            "{\"name\":\"Modo Armado\",\"uniq_id\":\"" + baseTopic + "_armed\",\"stat_t\":\"" + baseTopic + "/armed/state\",\"cmd_t\":\"" + baseTopic + "/armed/set\",\"ic\":\"mdi:shield-home\"," + avail + "," + dev + "}", true);

    publish("homeassistant/switch/" + baseTopic + "_relay/config",
            "{\"name\":\"Saida Rele/Alarme\",\"uniq_id\":\"" + baseTopic + "_relay\",\"stat_t\":\"" + baseTopic + "/relay/state\",\"cmd_t\":\"" + baseTopic + "/relay/set\",\"ic\":\"mdi:alarm-light\"," + avail + "," + dev + "}", true);

    publish("homeassistant/sensor/" + baseTopic + "_sd_free/config",
            "{\"name\":\"MicroSD Livre\",\"uniq_id\":\"" + baseTopic + "_sd_free\",\"stat_t\":\"" + baseTopic + "/sd_free_mb\",\"unit_of_meas\":\"MB\",\"ic\":\"mdi:micro-sd\"," + avail + "," + dev + "}", true);

    publish("homeassistant/sensor/" + baseTopic + "_conf/config",
            "{\"name\":\"Confianca IA\",\"uniq_id\":\"" + baseTopic + "_conf\",\"stat_t\":\"" + baseTopic + "/confidence\",\"unit_of_meas\":\"%\",\"ic\":\"mdi:account-eye\"," + avail + "," + dev + "}", true);
  }
};
