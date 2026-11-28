#pragma once
#include <Arduino.h>
#include <Preferences.h>

// ============================================================
// Configuracoes persistidas na NVS (Preferences)
// ============================================================

struct AppConfig {
  // Wi-Fi (STA + fallback AP) e Fuso Horario
  String wifiSsid = "SEU_WIFI";
  String wifiPass = "";
  String apSsid   = "S3CAM-SENTINELA";
  String apPass   = "12345678";
  int    tzOffsetH = -4; // UTC-4 (Manaus) por padrao

  // Login da Interface Web (HTTP Basic Auth)
  bool   webAuthEnabled = true;
  String webUser        = "admin";
  String webPass        = "sentinela123";

  // Telegram
  bool   tgEnabled = false;
  String tgToken   = "";
  String tgChatId  = "";

  // Deteccao de movimento (Estagio 1)
  bool  motionEnabled     = true;
  int   motionThreshold   = 26;    // Diferenca minima de brilho por bloco (10..60)
  float motionTriggerPct  = 4.0f;  // % de blocos da grade 16x12 para disparar

  // IA de deteccao de pessoas (Estagio 2 - ESP-DL PicoDet)
  bool  aiEnabled         = true;
  bool  aiOnlyOnMotion    = false; // false = roda IA periodicamente; true = so com movimento
  float aiScoreThr        = 0.70f; // Confianca minima (padrao oficial Espressif PicoDet = 0.70)
  int   aiConfirmFrames   = 2;     // Quantos frames seguidos para confirmar alerta
  int   alertCooldownSec  = 30;    // Intervalo minimo entre alertas (segundos)

  // MicroSD, Rotacao Automatica & Timelapse
  bool sdSaveEvents       = true;
  int  sdMaxFiles         = 300;   // Maximo de fotos por pasta (/eventos e /timelapse)
  int  sdMinFreeMB        = 500;   // Espaco minimo livre (MB) antes de apagar fotos antigas
  bool timelapseEnabled   = false;
  int  timelapseIntervalS = 60;

  // Camera (0=QVGA 320x240, 1=VGA 640x480, 2=SVGA 800x600)
  int  frameSize = 1; // VGA (640x480)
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
    cfg.tgEnabled          = p.getBool("tgEn", cfg.tgEnabled);
    cfg.tgToken            = p.getString("tgTok", cfg.tgToken);
    cfg.tgChatId           = p.getString("tgChat", cfg.tgChatId);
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
    p.putBool("tgEn", cfg.tgEnabled);
    p.putString("tgTok", cfg.tgToken);
    p.putString("tgChat", cfg.tgChatId);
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
