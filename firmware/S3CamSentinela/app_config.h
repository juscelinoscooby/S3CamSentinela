#pragma once
#include <Arduino.h>
#include <Preferences.h>

// ============================================================
// Configuracoes V2.0 persistidas na NVS (Preferences)
// Inclui: Login, Armado/Agenda, ROI, MQTT HA, Rele/Buzzer, AVI
// ============================================================

struct AppConfig {
  // Wi-Fi (STA + fallback AP) e Fuso Horario
  String wifiSsid = "SEU_WIFI";
  String wifiPass = "";
  String apSsid   = "S3CAM-SENTINELA";
  String apPass   = "12345678";
  int    tzOffsetH = -4; // UTC-4 (Manaus)

  // Login da Interface Web (HTTP Basic Auth)
  bool   webAuthEnabled = true;
  String webUser        = "admin";
  String webPass        = "sentinela123";

  // Modo Armado / Desarmado + Agendamento por Horario
  bool armed           = true;
  bool scheduleEnabled = false;
  int  schedStartH     = 22; // Inicio da janela armada (0..23)
  int  schedEndH       = 6;  // Fim da janela armada (0..23)

  // Zona de Deteccao (ROI normalizada 0.0..1.0)
  bool  roiEnabled = false;
  float roiX1      = 0.15f;
  float roiY1      = 0.15f;
  float roiX2      = 0.85f;
  float roiY2      = 0.85f;

  // Telegram
  bool   tgEnabled = false;
  String tgToken   = "";
  String tgChatId  = "";

  // Home Assistant (MQTT Discovery)
  bool   mqttEnabled = false;
  String mqttHost    = "";
  int    mqttPort    = 1883;
  String mqttUser    = "";
  String mqttPass    = "";
  String mqttPrefix  = "s3cam_sentinela";

  // Acionamento de Hardware (Rele / Buzzer / Refletor)
  bool relayEnabled   = false;
  int  relayPin       = 2;     // GPIO livre seguro (1, 2, 41, 42, 47, 48)
  bool relayActiveLow = false; // true para modulos rele ativo em LOW
  int  relayPulseSec  = 5;     // Duracao do pulso automatico (segundos)

  // Deteccao de movimento (Estagio 1)
  bool  motionEnabled     = true;
  int   motionThreshold   = 26;
  float motionTriggerPct  = 4.0f;

  // IA de deteccao de pessoas (Estagio 2 - ESP-DL PicoDet)
  bool  aiEnabled         = true;
  bool  aiOnlyOnMotion    = false;
  float aiScoreThr        = 0.70f;
  int   aiConfirmFrames   = 2;
  int   alertCooldownSec  = 30;

  // MicroSD, Rotacao FIFO, Timelapse & Clipes AVI
  bool sdSaveEvents       = true;
  int  sdMaxFiles         = 300;
  int  sdMinFreeMB        = 500;
  bool timelapseEnabled   = false;
  int  timelapseIntervalS = 60;
  bool aviEnabled         = false;
  int  aviDurationSec     = 6;     // Clipe curto de 3..15 segundos

  // Camera (0=QVGA, 1=VGA, 2=SVGA)
  int  frameSize = 1;
  int  vflip     = 0;
  int  hmirror   = 0;
};

class ConfigStore {
public:
  AppConfig cfg;

  void load() {
    Preferences p;
    if (!p.begin("sentinela", true)) return;
    cfg.wifiSsid           = p.getString("wifiSsid", cfg.wifiSsid);
    cfg.wifiPass           = p.getString("wifiPass", cfg.wifiPass);
    cfg.tzOffsetH          = p.getInt("tzOffH", cfg.tzOffsetH);
    cfg.webAuthEnabled     = p.getBool("authEn", cfg.webAuthEnabled);
    cfg.webUser            = p.getString("webUser", cfg.webUser);
    cfg.webPass            = p.getString("webPass", cfg.webPass);

    cfg.armed              = p.getBool("armed", cfg.armed);
    cfg.scheduleEnabled    = p.getBool("schEn", cfg.scheduleEnabled);
    cfg.schedStartH        = p.getInt("schStart", cfg.schedStartH);
    cfg.schedEndH          = p.getInt("schEnd", cfg.schedEndH);

    cfg.roiEnabled         = p.getBool("roiEn", cfg.roiEnabled);
    cfg.roiX1              = p.getFloat("roiX1", cfg.roiX1);
    cfg.roiY1              = p.getFloat("roiY1", cfg.roiY1);
    cfg.roiX2              = p.getFloat("roiX2", cfg.roiX2);
    cfg.roiY2              = p.getFloat("roiY2", cfg.roiY2);

    cfg.tgEnabled          = p.getBool("tgEn", cfg.tgEnabled);
    cfg.tgToken            = p.getString("tgTok", cfg.tgToken);
    cfg.tgChatId           = p.getString("tgChat", cfg.tgChatId);

    cfg.mqttEnabled        = p.getBool("mqEn", cfg.mqttEnabled);
    cfg.mqttHost           = p.getString("mqHost", cfg.mqttHost);
    cfg.mqttPort           = p.getInt("mqPort", cfg.mqttPort);
    cfg.mqttUser           = p.getString("mqUser", cfg.mqttUser);
    cfg.mqttPass           = p.getString("mqPass", cfg.mqttPass);
    cfg.mqttPrefix         = p.getString("mqPref", cfg.mqttPrefix);

    cfg.relayEnabled       = p.getBool("relEn", cfg.relayEnabled);
    cfg.relayPin           = p.getInt("relPin", cfg.relayPin);
    cfg.relayActiveLow     = p.getBool("relLow", cfg.relayActiveLow);
    cfg.relayPulseSec      = p.getInt("relSec", cfg.relayPulseSec);

    cfg.motionEnabled      = p.getBool("motEn", cfg.motionEnabled);
    cfg.motionThreshold    = p.getInt("motThr", cfg.motionThreshold);
    cfg.motionTriggerPct   = p.getFloat("motPct", cfg.motionTriggerPct);
    cfg.aiEnabled          = p.getBool("aiEn", cfg.aiEnabled);
    cfg.aiOnlyOnMotion     = p.getBool("aiOnMot", cfg.aiOnlyOnMotion);
    cfg.aiScoreThr         = p.getFloat("aiThr", cfg.aiScoreThr);
    cfg.aiConfirmFrames    = p.getInt("aiConf", cfg.aiConfirmFrames);
    cfg.alertCooldownSec   = p.getInt("coolS", cfg.alertCooldownSec);

    cfg.sdSaveEvents       = p.getBool("sdEvt", cfg.sdSaveEvents);
    cfg.sdMaxFiles         = p.getInt("sdMaxF", cfg.sdMaxFiles);
    cfg.sdMinFreeMB        = p.getInt("sdMinMB", cfg.sdMinFreeMB);
    cfg.timelapseEnabled   = p.getBool("tlEn", cfg.timelapseEnabled);
    cfg.timelapseIntervalS = p.getInt("tlInt", cfg.timelapseIntervalS);
    cfg.aviEnabled         = p.getBool("aviEn", cfg.aviEnabled);
    cfg.aviDurationSec     = p.getInt("aviSec", cfg.aviDurationSec);

    cfg.frameSize          = p.getInt("fSize", cfg.frameSize);
    cfg.vflip              = p.getInt("vflip", cfg.vflip);
    cfg.hmirror            = p.getInt("hmir", cfg.hmirror);
    p.end();
  }

  void save() {
    Preferences p;
    if (!p.begin("sentinela", false)) return;
    p.putString("wifiSsid", cfg.wifiSsid);
    p.putString("wifiPass", cfg.wifiPass);
    p.putInt("tzOffH", cfg.tzOffsetH);
    p.putBool("authEn", cfg.webAuthEnabled);
    p.putString("webUser", cfg.webUser);
    p.putString("webPass", cfg.webPass);

    p.putBool("armed", cfg.armed);
    p.putBool("schEn", cfg.scheduleEnabled);
    p.putInt("schStart", cfg.schedStartH);
    p.putInt("schEnd", cfg.schedEndH);

    p.putBool("roiEn", cfg.roiEnabled);
    p.putFloat("roiX1", cfg.roiX1);
    p.putFloat("roiY1", cfg.roiY1);
    p.putFloat("roiX2", cfg.roiX2);
    p.putFloat("roiY2", cfg.roiY2);

    p.putBool("tgEn", cfg.tgEnabled);
    p.putString("tgTok", cfg.tgToken);
    p.putString("tgChat", cfg.tgChatId);

    p.putBool("mqEn", cfg.mqttEnabled);
    p.putString("mqHost", cfg.mqttHost);
    p.putInt("mqPort", cfg.mqttPort);
    p.putString("mqUser", cfg.mqttUser);
    p.putString("mqPass", cfg.mqttPass);
    p.putString("mqPref", cfg.mqttPrefix);

    p.putBool("relEn", cfg.relayEnabled);
    p.putInt("relPin", cfg.relayPin);
    p.putBool("relLow", cfg.relayActiveLow);
    p.putInt("relSec", cfg.relayPulseSec);

    p.putBool("motEn", cfg.motionEnabled);
    p.putInt("motThr", cfg.motionThreshold);
    p.putFloat("motPct", cfg.motionTriggerPct);
    p.putBool("aiEn", cfg.aiEnabled);
    p.putBool("aiOnMot", cfg.aiOnlyOnMotion);
    p.putFloat("aiThr", cfg.aiScoreThr);
    p.putInt("aiConf", cfg.aiConfirmFrames);
    p.putInt("coolS", cfg.alertCooldownSec);

    p.putBool("sdEvt", cfg.sdSaveEvents);
    p.putInt("sdMaxF", cfg.sdMaxFiles);
    p.putInt("sdMinMB", cfg.sdMinFreeMB);
    p.putBool("tlEn", cfg.timelapseEnabled);
    p.putInt("tlInt", cfg.timelapseIntervalS);
    p.putBool("aviEn", cfg.aviEnabled);
    p.putInt("aviSec", cfg.aviDurationSec);

    p.putInt("fSize", cfg.frameSize);
    p.putInt("vflip", cfg.vflip);
    p.putInt("hmir", cfg.hmirror);
    p.end();
  }

  void reset() {
    Preferences p;
    if (p.begin("sentinela", false)) {
      p.clear();
      p.end();
    }
    cfg = AppConfig();
  }
};
