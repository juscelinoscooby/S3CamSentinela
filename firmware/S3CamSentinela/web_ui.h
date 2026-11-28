#pragma once
#include <pgmspace.h>

// ============================================================
// Dashboard Web V2.0 em Portugues (S3-CAM Sentinela IA)
// 4 Menus + 5 Sub-menus NVS + Armar/Desarmar + Agenda + ROI
// + Home Assistant MQTT + Rele/Buzzer + Clipes AVI + Web OTA
// ============================================================

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>S3-CAM Sentinela IA v2.0</title>
  <style>
    :root {
      --bg:#0b0f14; --side:#111720; --card:#161d27; --border:#273242;
      --txt:#e6edf3; --muted:#8b9bb0; --acc:#2ea043; --acc2:#3fb950;
      --warn:#d29922; --err:#f85149; --blue:#58a6ff;
    }
    * { box-sizing:border-box; }
    body { margin:0; font-family:system-ui,-apple-system,Segoe UI,sans-serif; background:var(--bg); color:var(--txt); min-height:100vh; display:flex; }

    /* Sidebar */
    aside { width:236px; background:var(--side); border-right:1px solid var(--border); padding:16px 12px; display:flex; flex-direction:column; gap:6px; flex-shrink:0; }
    .brand { padding:6px 10px 14px; border-bottom:1px solid var(--border); margin-bottom:6px; }
    .brand h1 { margin:0; font-size:1.06rem; letter-spacing:.2px; }
    .brand small { color:var(--muted); font-size:.75rem; }
    .nav-btn { display:flex; align-items:center; gap:9px; width:100%; text-align:left; padding:10px 12px; border-radius:8px; border:1px solid transparent; background:transparent; color:var(--muted); cursor:pointer; font-size:.9rem; font-weight:500; }
    .nav-btn:hover { background:#1a2230; color:var(--txt); }
    .nav-btn.active { background:#1c2a3a; color:#fff; border-color:#2f4c6e; }
    .side-foot { margin-top:auto; padding-top:12px; border-top:1px solid var(--border); font-size:.75rem; color:var(--muted); display:flex; flex-direction:column; gap:6px; }

    /* Main */
    main { flex:1; padding:16px 18px; min-width:0; max-width:1280px; }
    .topbar { display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between; gap:10px; margin-bottom:14px; }
    .pills { display:flex; gap:8px; flex-wrap:wrap; align-items:center; }
    .pill { font-size:.76rem; padding:4px 10px; border-radius:999px; background:#1b2330; border:1px solid var(--border); color:var(--muted); }
    .pill.ok { color:var(--acc2); border-color:#238636; }
    .pill.warn { color:#e3b341; border-color:#9e6a03; background:#2b210e; }
    .pill.alert { color:#ff7b72; border-color:#da3633; background:#2d1215; }

    .view { display:none; }
    .view.active { display:block; }

    .grid-live { display:grid; grid-template-columns:1.55fr 1fr; gap:14px; }
    .card { background:var(--card); border:1px solid var(--border); border-radius:10px; padding:14px; }
    .card h2 { margin:0 0 10px; font-size:.98rem; color:#d5e0ec; display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px; }
    .stage { position:relative; width:100%; background:#000; border-radius:8px; overflow:hidden; border:1px solid var(--border); min-height:240px; user-select:none; }
    .stage img { width:100%; display:block; pointer-events:none; }
    .stage canvas { position:absolute; inset:0; width:100%; height:100%; pointer-events:none; }
    .stage canvas.drawing { pointer-events:auto; cursor:crosshair; }
    .bar { display:flex; flex-wrap:wrap; gap:7px; margin-top:10px; }

    button, select, input { font:inherit; border-radius:6px; border:1px solid var(--border); background:#1d2532; color:var(--txt); padding:7px 11px; }
    button { cursor:pointer; font-size:.84rem; }
    button:hover { background:#273244; }
    button.primary { background:#238636; border-color:#2ea043; color:#fff; }
    button.primary:hover { background:#2ea043; }
    button.warn-btn { background:#6e4b0c; border-color:#d29922; color:#fff2cc; }
    button.warn-btn:hover { background:#8a5d0f; }
    button.danger { background:#5a1d22; border-color:#da3633; color:#ffdcd7; }
    button.danger:hover { background:#8e222a; }
    button.sm { padding:4px 9px; font-size:.76rem; }

    .stats { display:grid; grid-template-columns:1fr 1fr; gap:8px; }
    .stat { background:#0f141c; border:1px solid var(--border); border-radius:8px; padding:9px 10px; }
    .stat .k { font-size:.72rem; color:var(--muted); }
    .stat .v { font-size:.95rem; font-weight:600; margin-top:2px; }
    .prog-wrap { margin-top:10px; background:#0f141c; border:1px solid var(--border); border-radius:8px; padding:9px 10px; }
    .prog-bar { height:8px; background:#212a38; border-radius:999px; overflow:hidden; margin-top:6px; }
    .prog-fill { height:100%; background:linear-gradient(90deg,#2ea043,#58a6ff); width:0%; transition:width .3s; }

    /* Sub-tabs */
    .subtabs { display:flex; flex-wrap:wrap; gap:6px; margin-bottom:12px; border-bottom:1px solid var(--border); padding-bottom:10px; }
    .subtab { padding:6px 12px; border-radius:7px; border:1px solid var(--border); background:#111720; color:var(--muted); cursor:pointer; font-size:.82rem; }
    .subtab.active { background:#1f324a; color:#fff; border-color:#3a6496; }
    .subpane { display:none; }
    .subpane.active { display:grid; grid-template-columns:1fr 1fr; gap:12px; }
    .span2 { grid-column:1 / -1; }
    .sec-title { grid-column:1 / -1; font-size:.86rem; font-weight:600; color:var(--blue); padding-top:8px; margin-top:4px; border-top:1px solid var(--border); }

    label { display:flex; flex-direction:column; gap:4px; font-size:.82rem; color:var(--muted); }
    label.chk { flex-direction:row; align-items:center; gap:8px; color:var(--txt); padding-top:14px; }
    input[type=checkbox] { width:16px; height:16px; }
    .msg { font-size:.84rem; color:var(--blue); margin-top:8px; min-height:1.2em; }

    /* Galeria */
    .gal-grid { display:grid; grid-template-columns:repeat(auto-fill, minmax(200px, 1fr)); gap:10px; margin-top:10px; }
    .thumb { background:#0f141c; border:1px solid var(--border); border-radius:8px; overflow:hidden; display:flex; flex-direction:column; }
    .thumb img { width:100%; height:130px; object-fit:cover; background:#000; cursor:pointer; display:block; }
    .avi-box { width:100%; height:130px; background:linear-gradient(135deg,#142033,#0d1522); display:flex; flex-direction:column; align-items:center; justify-content:center; gap:6px; color:#79c0ff; font-weight:600; border-bottom:1px solid var(--border); }
    .avi-badge { font-size:.7rem; padding:2px 8px; border-radius:999px; background:#1f324a; border:1px solid #388bfd; }
    .thumb-meta { padding:8px; font-size:.76rem; display:flex; flex-direction:column; gap:5px; }
    .thumb-name { color:var(--txt); font-weight:500; word-break:break-all; }
    .thumb-acts { display:flex; gap:5px; justify-content:space-between; }

    /* Log */
    .log-table { width:100%; border-collapse:collapse; font-size:.84rem; margin-top:8px; }
    .log-table th, .log-table td { text-align:left; padding:9px 10px; border-bottom:1px solid var(--border); }
    .log-table th { color:var(--muted); font-weight:600; font-size:.76rem; text-transform:uppercase; }
    .tag { display:inline-block; padding:2px 8px; border-radius:999px; font-size:.72rem; font-weight:600; background:#252a33; color:#b1bac4; border:1px solid #484f58; }
    .tag.PESSOA { background:#2d1215; color:#ff7b72; border-color:#da3633; }
    .tag.TELEGRAM { background:#12263a; color:#79c0ff; border-color:#388bfd; }
    .tag.SD, .tag.AVI { background:#132a1d; color:#56d364; border-color:#2ea043; }
    .tag.RELE, .tag.AGENDA { background:#2b210e; color:#e3b341; border-color:#d29922; }
    .tag.MQTT, .tag.OTA { background:#22183a; color:#d2a8ff; border-color:#8957e5; }

    /* Lightbox */
    .modal { position:fixed; inset:0; background:rgba(0,0,0,.85); display:none; align-items:center; justify-content:center; z-index:99; padding:16px; }
    .modal.open { display:flex; }
    .modal-box { background:var(--card); border:1px solid var(--border); border-radius:10px; max-width:92vw; max-height:92vh; padding:12px; display:flex; flex-direction:column; gap:10px; }
    .modal-box img { max-width:86vw; max-height:74vh; border-radius:6px; object-fit:contain; background:#000; }

    .ota-box { background:#0f141c; border:1px dashed #3a6496; border-radius:8px; padding:12px; margin-top:6px; display:flex; flex-direction:column; gap:8px; }

    @media (max-width:860px){
      body { flex-direction:column; }
      aside { width:100%; flex-direction:row; overflow-x:auto; border-right:none; border-bottom:1px solid var(--border); padding:8px; align-items:center; }
      .brand, .side-foot { display:none; }
      .nav-btn { width:auto; white-space:nowrap; padding:8px 11px; }
      .grid-live, .subpane.active { grid-template-columns:1fr; }
    }
  </style>
</head>
<body>

<aside>
  <div class="brand">
    <h1>S3-CAM Sentinela</h1>
    <small>v2.0 &middot; ESP32-S3 + IA PicoDet</small>
  </div>
  <button class="nav-btn active" data-view="live" onclick="switchView('live', this)">Ao Vivo</button>
  <button class="nav-btn" data-view="gallery" onclick="switchView('gallery', this)">Midia (Fotos / AVI)</button>
  <button class="nav-btn" data-view="logs" onclick="switchView('logs', this)">Log de Alertas</button>
  <button class="nav-btn" data-view="config" onclick="switchView('config', this)">Configuracoes (NVS)</button>
  <div class="side-foot">
    <div><strong>Hora local:</strong> <span id="sideClock">--</span></div>
    <div><strong>IP:</strong> <span id="sideIp">--</span></div>
    <div><strong>MQTT HA:</strong> <span id="sideMqtt">--</span></div>
  </div>
</aside>

<main>
  <div class="topbar">
    <div class="pills">
      <button id="btnArm" class="sm primary" onclick="toggleArm()">ARMADO</button>
      <span id="badgeSched" class="pill" style="display:none">Agenda</span>
      <span id="badgeAi" class="pill">IA: carregando...</span>
      <span id="badgeSd" class="pill">SD: --</span>
      <span id="badgeAvi" class="pill alert" style="display:none">GRAVANDO AVI...</span>
      <span id="badgeClock" class="pill">Hora: --</span>
    </div>
    <div id="globalMsg" class="msg" style="margin:0"></div>
  </div>

  <!-- ================= VIEW 1: AO VIVO ================= -->
  <section id="view-live" class="view active">
    <div class="grid-live">
      <div class="card">
        <h2>
          <span>Monitoramento ao Vivo</span>
          <span id="roiHint" style="font-size:.76rem;color:var(--muted)">Stream MJPEG + Caixas IA + ROI</span>
        </h2>
        <div class="stage">
          <img id="streamImg" alt="Stream da camera">
          <canvas id="overlay"></canvas>
        </div>
        <div class="bar">
          <button class="primary" onclick="startStream()">Stream</button>
          <button onclick="stopStream()">Pausar</button>
          <button onclick="snapNow()">Foto</button>
          <button onclick="doAction('run_ai')">Rodar IA</button>
          <button onclick="doAction('save_sd')">Foto SD</button>
          <button onclick="doAction('rec_avi')">Gravar AVI</button>
          <button id="btnRelay" onclick="triggerRelay('pulse')">Rele/Alarme</button>
          <button id="btnRoiDraw" onclick="toggleRoiDraw()">Desenhar Zona (ROI)</button>
          <button id="btnRoiClear" onclick="clearRoi()" style="display:none">Limpar Zona</button>
          <button onclick="toggleFlip('vflip')">Inv V</button>
          <button onclick="toggleFlip('hmirror')">Esp H</button>
        </div>
      </div>

      <div class="card">
        <h2>Telemetria em Tempo Real</h2>
        <div class="stats">
          <div class="stat"><div class="k">Pessoas Detectadas</div><div class="v" id="stPerson">0</div></div>
          <div class="stat"><div class="k">Melhor Confianca IA</div><div class="v" id="stScore">0%</div></div>
          <div class="stat"><div class="k">Movimento (Grade)</div><div class="v" id="stMotion">0%</div></div>
          <div class="stat"><div class="k">Inferencia PicoDet</div><div class="v" id="stInfer">-- ms</div></div>
          <div class="stat"><div class="k">PSRAM / Heap</div><div class="v" id="stMem">--</div></div>
          <div class="stat"><div class="k">Alertas Telegram</div><div class="v" id="stTg">0</div></div>
          <div class="stat"><div class="k">Midia Sessao SD</div><div class="v" id="stSdCnt">0</div></div>
          <div class="stat"><div class="k">Rele / Zona ROI</div><div class="v" id="stHw">--</div></div>
        </div>

        <div class="prog-wrap">
          <div style="display:flex;justify-content:space-between;font-size:.78rem">
            <span style="color:var(--muted)">Uso do MicroSD (FIFO apagadas: <span id="stPruned">0</span>)</span>
            <span id="sdBarTxt">--</span>
          </div>
          <div class="prog-bar"><div id="sdBarFill" class="prog-fill"></div></div>
        </div>

        <div style="margin-top:10px;font-size:.8rem;color:var(--muted);line-height:1.55">
          <div><strong>Ultimo Telegram:</strong> <span id="stTgLast">--</span></div>
          <div><strong>Ultima midia SD:</strong> <span id="stSdLast">--</span></div>
          <div><strong>Home Assistant MQTT:</strong> <span id="stMqtt">--</span></div>
        </div>
      </div>
    </div>
  </section>

  <!-- ================= VIEW 2: GERENCIAR MIDIA ================= -->
  <section id="view-gallery" class="view">
    <div class="card">
      <h2>
        <span>Galeria e Gerenciamento do MicroSD</span>
        <span style="display:flex;gap:6px;flex-wrap:wrap">
          <button class="sm" onclick="loadSdFiles()">Atualizar</button>
          <button class="sm" onclick="doAction('rec_avi')">Gravar Clipe AVI</button>
          <button class="sm" onclick="doAction('remount_sd')">Montar SD</button>
          <button class="sm danger" onclick="clearFolder('eventos')">Limpar Eventos</button>
          <button class="sm danger" onclick="clearFolder('timelapse')">Limpar Timelapse</button>
        </span>
      </h2>
      <div class="subtabs">
        <button class="subtab active" onclick="setGalFilter('all', this)">Todas</button>
        <button class="subtab" onclick="setGalFilter('eventos', this)">Eventos</button>
        <button class="subtab" onclick="setGalFilter('avi', this)">Clipes AVI</button>
        <button class="subtab" onclick="setGalFilter('timelapse', this)">Timelapse</button>
      </div>
      <div id="galInfo" style="font-size:.82rem;color:var(--muted)">Carregando galeria...</div>
      <div id="galGrid" class="gal-grid"></div>
    </div>
  </section>

  <!-- ================= VIEW 3: LOG DE ALERTAS ================= -->
  <section id="view-logs" class="view">
    <div class="card">
      <h2>
        <span>Log de Alertas (Data e Hora)</span>
        <span style="display:flex;gap:6px;flex-wrap:wrap">
          <button class="sm" onclick="loadLogs()">Atualizar</button>
          <button class="sm danger" onclick="clearLogs()">Limpar Log</button>
        </span>
      </h2>
      <div class="subtabs">
        <button class="subtab active" onclick="setLogFilter('ALL', this)">Todos</button>
        <button class="subtab" onclick="setLogFilter('PESSOA', this)">Pessoas</button>
        <button class="subtab" onclick="setLogFilter('TELEGRAM', this)">Telegram</button>
        <button class="subtab" onclick="setLogFilter('AVI', this)">Clipes AVI</button>
        <button class="subtab" onclick="setLogFilter('RELE', this)">Rele</button>
        <button class="subtab" onclick="setLogFilter('MQTT', this)">MQTT</button>
        <button class="subtab" onclick="setLogFilter('SD', this)">MicroSD</button>
        <button class="subtab" onclick="setLogFilter('SISTEMA', this)">Sistema</button>
      </div>
      <div style="overflow-x:auto">
        <table class="log-table">
          <thead>
            <tr><th>Data e Hora</th><th>Tipo</th><th>Detalhes</th><th>Midia</th></tr>
          </thead>
          <tbody id="logBody">
            <tr><td colspan="4" style="color:var(--muted)">Carregando historico...</td></tr>
          </tbody>
        </table>
      </div>
    </div>
  </section>

  <!-- ================= VIEW 4: CONFIGURACOES (5 SUB-MENUS) ================= -->
  <section id="view-config" class="view">
    <div class="card">
      <h2>Configuracoes Salvas na NVS</h2>
      <div class="subtabs">
        <button class="subtab active" onclick="switchCfgTab('ia', this)">1. IA, Agenda &amp; ROI</button>
        <button class="subtab" onclick="switchCfgTab('tg', this)">2. Telegram &amp; Home Assistant</button>
        <button class="subtab" onclick="switchCfgTab('sd', this)">3. MicroSD, Timelapse &amp; AVI</button>
        <button class="subtab" onclick="switchCfgTab('hw', this)">4. Hardware (Rele) &amp; Rede</button>
        <button class="subtab" onclick="switchCfgTab('sec', this)">5. Login &amp; Web OTA</button>
      </div>

      <form id="cfgForm" onsubmit="saveConfig(event)">
        <!-- Sub-menu 1: IA, Agenda & ROI -->
        <div id="cfg-ia" class="subpane active">
          <label class="chk"><input type="checkbox" name="armed" id="f_armed"> Modo Armado (alertas, rele e AVI ativos)</label>
          <label class="chk"><input type="checkbox" name="scheduleEnabled" id="f_scheduleEnabled"> Ativar Agendamento por Horario</label>
          <label>Hora Inicio da Janela Armada (0..23)<input name="schedStartH" id="f_schedStartH" type="number" min="0" max="23"></label>
          <label>Hora Fim da Janela Armada (0..23)<input name="schedEndH" id="f_schedEndH" type="number" min="0" max="23"></label>

          <label class="chk"><input type="checkbox" name="roiEnabled" id="f_roiEnabled"> Ativar Zona de Deteccao (ROI desenhada no Ao Vivo)</label>
          <div style="font-size:.78rem;color:var(--muted);padding-top:16px">Zona atual: <span id="cfgRoiTxt">Tela inteira</span></div>

          <div class="sec-title">Motor de Visao (Movimento + IA PicoDet)</div>
          <label class="chk"><input type="checkbox" name="aiEnabled" id="f_aiEnabled"> Ativar IA de Pessoas (PicoDet)</label>
          <label class="chk"><input type="checkbox" name="motionEnabled" id="f_motionEnabled"> Ativar Deteccao de Movimento</label>
          <label class="chk"><input type="checkbox" name="aiOnlyOnMotion" id="f_aiOnlyOnMotion"> Rodar IA apenas quando houver movimento</label>
          <label>Resolucao da Camera
            <select name="frameSize" id="f_frameSize">
              <option value="0">QVGA (320x240 - mais rapida)</option>
              <option value="1">VGA (640x480 - recomendada)</option>
              <option value="2">SVGA (800x600)</option>
            </select>
          </label>
          <label>Confianca Minima IA (0.30..0.85)<input name="aiScoreThr" id="f_aiScoreThr" type="number" step="0.05" min="0.30" max="0.85"></label>
          <label>Confirmacao Temporal (frames seguidos)<input name="aiConfirmFrames" id="f_aiConfirmFrames" type="number" min="1" max="5"></label>
          <label>Sensibilidade Movimento (10=alta, 60=baixa)<input name="motionThreshold" id="f_motionThreshold" type="number" min="10" max="60"></label>
          <label>Area Minima de Movimento (%)<input name="motionTriggerPct" id="f_motionTriggerPct" type="number" step="0.5" min="1" max="50"></label>
        </div>

        <!-- Sub-menu 2: Telegram & Home Assistant (MQTT) -->
        <div id="cfg-tg" class="subpane">
          <label class="chk"><input type="checkbox" name="tgEnabled" id="f_tgEnabled"> Ativar Alertas Automaticos no Telegram</label>
          <label>Cooldown entre Alertas (segundos)<input name="alertCooldownSec" id="f_alertCooldownSec" type="number" min="5" max="3600"></label>
          <label>Telegram Bot Token<input name="tgToken" id="f_tgToken" placeholder="123456:ABC..."></label>
          <label>Telegram Chat ID<input name="tgChatId" id="f_tgChatId" placeholder="Ex: 123456789"></label>
          <div class="span2" style="display:flex;gap:8px">
            <button type="button" onclick="doAction('detect_tg')" style="flex:1">Detectar Chat ID</button>
            <button type="button" onclick="doAction('test_tg')" style="flex:1">Testar Telegram</button>
          </div>

          <div class="sec-title">Home Assistant (MQTT Auto-Discovery)</div>
          <label class="chk"><input type="checkbox" name="mqttEnabled" id="f_mqttEnabled"> Ativar Integracao Home Assistant (MQTT)</label>
          <div style="font-size:.8rem;color:var(--muted);padding-top:16px">Status MQTT: <strong id="cfgMqttSt">--</strong></div>
          <label>Broker MQTT Host / IP<input name="mqttHost" id="f_mqttHost" placeholder="Ex: 192.168.1.50"></label>
          <label>Porta MQTT<input name="mqttPort" id="f_mqttPort" type="number" min="1" max="65535" placeholder="1883"></label>
          <label>Usuario MQTT (opcional)<input name="mqttUser" id="f_mqttUser" placeholder="homeassistant"></label>
          <label>Senha MQTT (vazio mantem atual)<input name="mqttPass" id="f_mqttPass" type="password" placeholder="Deixe vazio para manter"></label>
          <label>Prefixo do Topico MQTT<input name="mqttPrefix" id="f_mqttPrefix" placeholder="s3cam_sentinela"></label>
        </div>

        <!-- Sub-menu 3: MicroSD, Timelapse & Clipes AVI -->
        <div id="cfg-sd" class="subpane">
          <label class="chk"><input type="checkbox" name="sdSaveEvents" id="f_sdSaveEvents"> Salvar foto JPG no SD ao detectar pessoa</label>
          <label class="chk"><input type="checkbox" name="aviEnabled" id="f_aviEnabled"> Gravar Clipe AVI (MJPEG) ao detectar pessoa</label>
          <label>Duracao do Clipe AVI (3..15 segundos)<input name="aviDurationSec" id="f_aviDurationSec" type="number" min="3" max="15"></label>
          <label class="chk"><input type="checkbox" name="timelapseEnabled" id="f_timelapseEnabled"> Ativar Timelapse no MicroSD</label>
          <label>Limite de arquivos por pasta (FIFO)<input name="sdMaxFiles" id="f_sdMaxFiles" type="number" min="20" max="5000"></label>
          <label>Espaco minimo livre no SD (MB)<input name="sdMinFreeMB" id="f_sdMinFreeMB" type="number" min="50" max="10000"></label>
          <label>Intervalo Timelapse (segundos)<input name="timelapseIntervalS" id="f_timelapseIntervalS" type="number" min="10" max="86400"></label>
          <div style="display:flex;align-items:flex-end;gap:8px">
            <button type="button" onclick="doAction('remount_sd')" style="flex:1">Remontar MicroSD</button>
            <button type="button" onclick="doAction('rec_avi')" style="flex:1">Gravar AVI Teste</button>
          </div>
        </div>

        <!-- Sub-menu 4: Hardware (Rele / Buzzer) & Rede -->
        <div id="cfg-hw" class="subpane">
          <label class="chk"><input type="checkbox" name="relayEnabled" id="f_relayEnabled"> Ativar Saida Hardware (Rele / Buzzer / Refletor)</label>
          <label class="chk"><input type="checkbox" name="relayActiveLow" id="f_relayActiveLow"> Modulo Rele Ativo em LOW (invertido)</label>
          <label>Pino GPIO Livre (seguro para S3-CAM)
            <select name="relayPin" id="f_relayPin">
              <option value="2">GPIO 2 (Padrao recomendado)</option>
              <option value="1">GPIO 1</option>
              <option value="41">GPIO 41</option>
              <option value="42">GPIO 42</option>
              <option value="47">GPIO 47</option>
              <option value="48">GPIO 48 (LED RGB onboard)</option>
            </select>
          </label>
          <label>Duracao do Pulso Automatico (1..60 seg)<input name="relayPulseSec" id="f_relayPulseSec" type="number" min="1" max="60"></label>
          <div class="span2" style="display:flex;gap:8px">
            <button type="button" onclick="triggerRelay('pulse')" style="flex:1">Testar Pulso</button>
            <button type="button" onclick="triggerRelay('on')" style="flex:1">Ligar Saida</button>
            <button type="button" onclick="triggerRelay('off')" style="flex:1">Desligar Saida</button>
          </div>

          <div class="sec-title">Rede Wi-Fi &amp; Relogio NTP</div>
          <label>Wi-Fi SSID<input name="wifiSsid" id="f_wifiSsid"></label>
          <label>Wi-Fi Senha (vazio mantem atual)<input name="wifiPass" id="f_wifiPass" type="password" placeholder="Deixe vazio para manter"></label>
          <label>Fuso Horario (UTC)
            <select name="tzOffsetH" id="f_tzOffsetH">
              <option value="-5">UTC-5 (Acre)</option>
              <option value="-4">UTC-4 (Manaus / Amazonas)</option>
              <option value="-3">UTC-3 (Brasilia / Sao Paulo)</option>
              <option value="-2">UTC-2 (Fernando de Noronha)</option>
            </select>
          </label>
          <div style="display:flex;align-items:flex-end">
            <button type="button" class="danger" onclick="rebootCam()" style="width:100%">Reiniciar Placa</button>
          </div>
        </div>

        <!-- Sub-menu 5: Login & Web OTA -->
        <div id="cfg-sec" class="subpane">
          <label class="chk"><input type="checkbox" name="webAuthEnabled" id="f_webAuthEnabled"> Exigir Login (HTTP Basic Auth)</label>
          <div></div>
          <label>Usuario de Login<input name="webUser" id="f_webUser" placeholder="admin"></label>
          <label>Nova Senha (vazio mantem atual)<input name="webPass" id="f_webPass" type="password" placeholder="Deixe vazio para manter"></label>

          <div class="sec-title">Atualizacao de Firmware via Wi-Fi (Web OTA)</div>
          <div class="ota-box span2">
            <div style="font-size:.82rem;color:var(--muted)">
              Selecione o arquivo compilado <strong>S3CamSentinela.ino.bin</strong> (slot OTA 6,5 MB). Nao desligue a camera durante o envio.
            </div>
            <div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center">
              <input type="file" id="otaFile" accept=".bin" style="flex:1">
              <button type="button" class="primary" onclick="uploadOta()">Atualizar Firmware (.bin)</button>
            </div>
            <div class="prog-bar"><div id="otaBarFill" class="prog-fill"></div></div>
            <div id="otaMsg" class="msg" style="margin:0"></div>
          </div>
        </div>

        <div class="bar" style="margin-top:16px;padding-top:12px;border-top:1px solid var(--border);justify-content:space-between;align-items:center">
          <span id="cfgMsg" class="msg" style="margin:0"></span>
          <button type="submit" class="primary" style="min-width:220px">Salvar Configuracoes na NVS</button>
        </div>
      </form>
    </div>
  </section>
</main>

<!-- Modal Lightbox para ampliar fotos JPG -->
<div id="modal" class="modal" onclick="if(event.target===this) closeModal()">
  <div class="modal-box">
    <div style="display:flex;justify-content:space-between;align-items:center;gap:10px">
      <strong id="modalTitle" style="font-size:.9rem"></strong>
      <button class="sm" onclick="closeModal()">Fechar</button>
    </div>
    <img id="modalImg" alt="Preview">
    <div style="display:flex;gap:8px;justify-content:flex-end">
      <a id="modalDl" download style="text-decoration:none"><button class="sm primary" type="button">Baixar JPG</button></a>
      <button id="modalDelBtn" class="sm danger" type="button">Excluir Foto</button>
    </div>
  </div>
</div>

<script>
const img = document.getElementById('streamImg');
const cv = document.getElementById('overlay');
const ctx = cv.getContext('2d');
const streamBase = `${location.protocol}//${location.hostname}:81/stream`;
let streamKey = '';
let streamStarted = false;
let flipState = { vflip: 0, hmirror: 0 };
let armedState = true;
let lastStatus = null;
let allSdFiles = [];
let galFilter = 'all';
let allLogs = [];
let logFilter = 'ALL';

// Estado de desenho interativo da Zona ROI
let roiDrawMode = false;
let roiDragging = false;
let roiStart = null;
let roiTemp = null;

function setMsg(t){ document.getElementById('globalMsg').textContent = t; }

function switchView(name, btn){
  document.querySelectorAll('.view').forEach(v => v.classList.remove('active'));
  document.getElementById('view-' + name).classList.add('active');
  document.querySelectorAll('.nav-btn').forEach(b => b.classList.remove('active'));
  if (btn) btn.classList.add('active');
  if (name === 'gallery') loadSdFiles();
  if (name === 'logs') loadLogs();
  if (name === 'config') loadConfig();
}

function switchCfgTab(name, btn){
  document.querySelectorAll('.subpane').forEach(p => p.classList.remove('active'));
  document.getElementById('cfg-' + name).classList.add('active');
  btn.parentElement.querySelectorAll('.subtab').forEach(b => b.classList.remove('active'));
  btn.classList.add('active');
}

function startStream(){
  const q = streamKey ? `key=${encodeURIComponent(streamKey)}&t=${Date.now()}` : `t=${Date.now()}`;
  img.src = `${streamBase}?${q}`;
  streamStarted = true;
}
function stopStream(){ img.src = ''; streamStarted = false; ctx.clearRect(0,0,cv.width,cv.height); }
function snapNow(){ img.src = '/capture?t=' + Date.now(); streamStarted = false; }

async function toggleArm(){
  const next = armedState ? 0 : 1;
  try {
    const r = await fetch('/api/arm?val=' + next, { method:'POST' });
    setMsg(await r.text());
    pollStatus();
  } catch(e){ setMsg('Erro: ' + e); }
}

async function triggerRelay(state){
  try {
    const r = await fetch('/api/relay?state=' + encodeURIComponent(state), { method:'POST' });
    setMsg(await r.text());
    pollStatus();
  } catch(e){ setMsg('Erro: ' + e); }
}

async function doAction(act){
  setMsg('Executando ' + act + '...');
  try {
    const r = await fetch('/api/action?cmd=' + act, { method:'POST' });
    setMsg(await r.text());
    setTimeout(pollStatus, 900);
    if (act === 'save_sd' || act === 'remount_sd' || act === 'rec_avi') setTimeout(loadSdFiles, 2500);
    if (act === 'detect_tg') setTimeout(loadConfig, 2400);
  } catch(e){ setMsg('Erro: ' + e); }
}

async function rebootCam(){
  if (!confirm('Reiniciar a ESP32-S3-CAM agora?')) return;
  await fetch('/api/reboot', { method:'POST' });
  setMsg('Reiniciando placa... aguarde 8 segundos.');
}

async function toggleFlip(name){
  flipState[name] = flipState[name] ? 0 : 1;
  await fetch(`/api/control?var=${name}&val=${flipState[name]}`);
}

// ================= ROI Interativo no Canvas =================
function toggleRoiDraw(){
  roiDrawMode = !roiDrawMode;
  cv.classList.toggle('drawing', roiDrawMode);
  document.getElementById('btnRoiDraw').className = roiDrawMode ? 'warn-btn' : '';
  document.getElementById('roiHint').textContent = roiDrawMode
    ? 'ARRASTE NO VIDEO para definir a Zona de Deteccao (ROI)...'
    : 'Stream MJPEG + Caixas IA + ROI';
}

async function clearRoi(){
  const r = await fetch('/api/config', {
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'roiEnabled=0'
  });
  setMsg('Zona ROI desativada (monitorando tela inteira).');
  roiTemp = null;
  pollStatus();
}

function getNormPos(ev){
  const rect = cv.getBoundingClientRect();
  const pt = ev.touches ? ev.touches[0] : ev;
  const x = Math.max(0, Math.min(1, (pt.clientX - rect.left) / rect.width));
  const y = Math.max(0, Math.min(1, (pt.clientY - rect.top) / rect.height));
  return { x, y };
}

function startRoiDrag(ev){
  if (!roiDrawMode) return;
  ev.preventDefault();
  roiDragging = true;
  roiStart = getNormPos(ev);
  roiTemp = { x1:roiStart.x, y1:roiStart.y, x2:roiStart.x, y2:roiStart.y };
}
function moveRoiDrag(ev){
  if (!roiDragging) return;
  ev.preventDefault();
  const p = getNormPos(ev);
  roiTemp = {
    x1: Math.min(roiStart.x, p.x), y1: Math.min(roiStart.y, p.y),
    x2: Math.max(roiStart.x, p.x), y2: Math.max(roiStart.y, p.y)
  };
  if (lastStatus) drawBoxes(lastStatus);
}
async function endRoiDrag(ev){
  if (!roiDragging) return;
  ev.preventDefault();
  roiDragging = false;
  toggleRoiDraw();
  if (!roiTemp || (roiTemp.x2 - roiTemp.x1) < 0.06 || (roiTemp.y2 - roiTemp.y1) < 0.06) {
    roiTemp = null;
    setMsg('Zona muito pequena; tente desenhar novamente.');
    return;
  }
  const body = `roiEnabled=1&roiX1=${roiTemp.x1.toFixed(3)}&roiY1=${roiTemp.y1.toFixed(3)}&roiX2=${roiTemp.x2.toFixed(3)}&roiY2=${roiTemp.y2.toFixed(3)}`;
  await fetch('/api/config', {
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body
  });
  roiTemp = null;
  setMsg('Zona de Deteccao (ROI) salva na NVS!');
  pollStatus();
}

cv.addEventListener('mousedown', startRoiDrag);
window.addEventListener('mousemove', moveRoiDrag);
window.addEventListener('mouseup', endRoiDrag);
cv.addEventListener('touchstart', startRoiDrag, { passive:false });
cv.addEventListener('touchmove', moveRoiDrag, { passive:false });
cv.addEventListener('touchend', endRoiDrag);

// ================= Web OTA =================
function uploadOta(){
  const inp = document.getElementById('otaFile');
  const msg = document.getElementById('otaMsg');
  const bar = document.getElementById('otaBarFill');
  if (!inp.files || !inp.files.length) {
    msg.textContent = 'Selecione um arquivo .bin primeiro.';
    return;
  }
  const file = inp.files[0];
  if (!confirm(`Enviar firmware "${file.name}" (${Math.round(file.size/1024)} KB) via Wi-Fi OTA?`)) return;
  stopStream();
  msg.textContent = 'Enviando firmware via OTA... aguarde.';
  bar.style.width = '0%';

  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/api/ota', true);
  xhr.upload.onprogress = (e) => {
    if (e.lengthComputable) {
      const pct = Math.round((e.loaded / e.total) * 100);
      bar.style.width = pct + '%';
      msg.textContent = `Enviando firmware: ${pct}% (${Math.round(e.loaded/1024)} / ${Math.round(e.total/1024)} KB)`;
    }
  };
  xhr.onload = () => {
    msg.textContent = xhr.responseText || ('Status HTTP ' + xhr.status);
    if (xhr.status === 200) {
      bar.style.width = '100%';
      setTimeout(() => location.reload(), 9000);
    }
  };
  xhr.onerror = () => { msg.textContent = 'Erro de rede durante envio OTA.'; };
  xhr.send(file);
}

// ================= Galeria & Lightbox =================
function openModal(path){
  const url = '/sd/file?path=' + encodeURIComponent(path);
  if (path.toLowerCase().endsWith('.avi')) {
    window.open(url, '_blank');
    return;
  }
  document.getElementById('modalTitle').textContent = path;
  document.getElementById('modalImg').src = url;
  const dl = document.getElementById('modalDl');
  dl.href = url;
  dl.download = path.split('/').pop();
  document.getElementById('modalDelBtn').onclick = async () => {
    await delFile(path);
    closeModal();
  };
  document.getElementById('modal').classList.add('open');
}
function closeModal(){ document.getElementById('modal').classList.remove('open'); }

async function delFile(path){
  if (!confirm('Apagar ' + path + '?')) return;
  const r = await fetch('/api/sd/delete?path=' + encodeURIComponent(path), { method:'POST' });
  setMsg(await r.text());
  loadSdFiles();
  pollStatus();
}

async function clearFolder(folder){
  if (!confirm('Apagar TODOS os arquivos da pasta /' + folder + '?')) return;
  const r = await fetch('/api/sd/clear?folder=' + encodeURIComponent(folder), { method:'POST' });
  setMsg(await r.text());
  loadSdFiles();
  pollStatus();
}

function setGalFilter(f, btn){
  galFilter = f;
  btn.parentElement.querySelectorAll('.subtab').forEach(b => b.classList.remove('active'));
  btn.classList.add('active');
  renderGallery();
}

function renderGallery(){
  const list = allSdFiles.filter(f => {
    if (galFilter === 'all') return true;
    if (galFilter === 'avi') return f.path.toLowerCase().endsWith('.avi');
    return f.path.startsWith('/' + galFilter + '/');
  });
  document.getElementById('galInfo').textContent = `Mostrando ${list.length} arquivo(s) mais recentes.`;
  const grid = document.getElementById('galGrid');
  if (!list.length) {
    grid.innerHTML = '<div style="color:var(--muted);font-size:.84rem;padding:12px 0">Nenhum arquivo encontrado neste filtro.</div>';
    return;
  }
  grid.innerHTML = list.map(f => {
    const url = '/sd/file?path=' + encodeURIComponent(f.path);
    const shortName = f.path.split('/').pop();
    const isAvi = shortName.toLowerCase().endsWith('.avi');
    const folder = isAvi ? 'Clipe AVI' : (f.path.startsWith('/eventos/') ? 'Evento' : 'Timelapse');
    const mediaEl = isAvi
      ? `<div class="avi-box"><span class="avi-badge">VIDEO AVI (MJPEG)</span><span style="font-size:.76rem;color:var(--muted)">${Math.round(f.size/1024)} KB</span></div>`
      : `<img src="${url}" loading="lazy" onclick="openModal('${f.path}')" alt="${shortName}">`;
    return `<div class="thumb">
      ${mediaEl}
      <div class="thumb-meta">
        <div class="thumb-name">${shortName}</div>
        <div style="color:var(--muted)">${folder} &middot; ${Math.round(f.size/1024)} KB</div>
        <div class="thumb-acts">
          ${isAvi ? '' : `<button class="sm" onclick="openModal('${f.path}')">Ver</button>`}
          <a href="${url}" download="${shortName}"><button class="sm primary" type="button">Baixar</button></a>
          <button class="sm danger" onclick="delFile('${f.path}')">Excluir</button>
        </div>
      </div>
    </div>`;
  }).join('');
}

async function loadSdFiles(){
  try {
    allSdFiles = await (await fetch('/api/sd')).json();
    renderGallery();
  } catch(e){
    document.getElementById('galInfo').textContent = 'MicroSD indisponivel.';
  }
}

// ================= Log de Alertas =================
function setLogFilter(f, btn){
  logFilter = f;
  btn.parentElement.querySelectorAll('.subtab').forEach(b => b.classList.remove('active'));
  btn.classList.add('active');
  renderLogs();
}

function renderLogs(){
  const list = allLogs.filter(x => logFilter === 'ALL' || x.type === logFilter);
  const tb = document.getElementById('logBody');
  if (!list.length) {
    tb.innerHTML = '<tr><td colspan="4" style="color:var(--muted)">Nenhum registro neste filtro.</td></tr>';
    return;
  }
  tb.innerHTML = list.map(x => {
    let mediaBtn = '--';
    if (x.photo) {
      if (x.photo.toLowerCase().endsWith('.avi')) {
        const url = '/sd/file?path=' + encodeURIComponent(x.photo);
        mediaBtn = `<a href="${url}" download><button class="sm primary" type="button">Baixar AVI</button></a>`;
      } else {
        mediaBtn = `<button class="sm" onclick="openModal('${x.photo}')">Ver Foto</button>`;
      }
    }
    return `<tr>
      <td style="white-space:nowrap;color:var(--muted)">${x.dt}</td>
      <td><span class="tag ${x.type}">${x.type}</span></td>
      <td>${x.detail}</td>
      <td>${mediaBtn}</td>
    </tr>`;
  }).join('');
}

async function loadLogs(){
  try {
    allLogs = await (await fetch('/api/logs')).json();
    renderLogs();
  } catch(e){}
}

async function clearLogs(){
  if (!confirm('Limpar todo o historico de alertas?')) return;
  await fetch('/api/logs/clear', { method:'POST' });
  loadLogs();
}

// ================= Canvas Overlay (ROI + Caixas IA) =================
function drawBoxes(st){
  const w = img.clientWidth || 640, h = img.clientHeight || 480;
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  ctx.clearRect(0,0,w,h);

  // Desenha Zona ROI (ativa ou sendo arrastada)
  const roi = roiTemp || (st.roiEnabled ? { x1:st.roiX1, y1:st.roiY1, x2:st.roiX2, y2:st.roiY2 } : null);
  if (roi) {
    const rx = roi.x1 * w, ry = roi.y1 * h, rw = (roi.x2 - roi.x1) * w, rh = (roi.y2 - roi.y1) * h;
    ctx.save();
    ctx.setLineDash([8, 5]);
    ctx.lineWidth = 2;
    ctx.strokeStyle = '#e3b341';
    ctx.fillStyle = 'rgba(227,179,65,0.08)';
    ctx.fillRect(rx, ry, rw, rh);
    ctx.strokeRect(rx, ry, rw, rh);
    ctx.fillStyle = '#e3b341';
    ctx.font = 'bold 12px system-ui, sans-serif';
    ctx.fillText('Zona ROI', rx + 6, Math.max(14, ry + 15));
    ctx.restore();
  }

  if (!st.boxes || !st.boxes.length || !st.imgW || !st.imgH) return;
  const sx = w / st.imgW, sy = h / st.imgH;
  ctx.lineWidth = 3;
  ctx.font = 'bold 14px system-ui, sans-serif';
  for (const b of st.boxes) {
    const x = b.x1 * sx, y = b.y1 * sy, bw = (b.x2 - b.x1) * sx, bh = (b.y2 - b.y1) * sy;
    ctx.strokeStyle = '#3fb950';
    ctx.strokeRect(x, y, bw, bh);
    const lbl = `Pessoa ${Math.round(b.score * 100)}%`;
    const tw = ctx.measureText(lbl).width + 10;
    ctx.fillStyle = 'rgba(46,160,67,0.85)';
    ctx.fillRect(x, Math.max(0, y - 22), tw, 22);
    ctx.fillStyle = '#fff';
    ctx.fillText(lbl, x + 5, Math.max(15, y - 6));
  }
}

// ================= Polling Telemetria =================
async function pollStatus(){
  try {
    const st = await (await fetch('/api/status')).json();
    lastStatus = st;
    if (st.streamKey && !streamStarted && !streamKey) {
      streamKey = st.streamKey;
      startStream();
    } else if (st.streamKey) {
      streamKey = st.streamKey;
    }

    armedState = !!st.armed;
    const btnArm = document.getElementById('btnArm');
    btnArm.textContent = st.armed ? 'ARMADO' : 'DESARMADO';
    btnArm.className = st.armed ? 'sm primary' : 'sm warn-btn';

    const bSched = document.getElementById('badgeSched');
    if (st.scheduleEnabled) {
      bSched.style.display = 'inline-block';
      bSched.textContent = st.effectiveArmed ? 'Agenda: Ativa' : 'Agenda: Em espera';
      bSched.className = st.effectiveArmed ? 'pill ok' : 'pill warn';
    } else {
      bSched.style.display = 'none';
    }

    document.getElementById('badgeAvi').style.display = st.aviRecording ? 'inline-block' : 'none';
    document.getElementById('btnRoiClear').style.display = st.roiEnabled ? 'inline-block' : 'none';

    document.getElementById('sideIp').textContent = (st.apMode ? 'AP ' : '') + st.ip;
    document.getElementById('sideClock').textContent = st.now || '--';
    document.getElementById('sideMqtt').textContent = st.mqttConnected ? 'Conectado' : 'Off';
    document.getElementById('badgeClock').textContent = st.now || '--';

    const bAi = document.getElementById('badgeAi');
    if (st.personCount > 0) {
      bAi.textContent = `PESSOA DETECTADA (${st.personCount})`;
      bAi.className = 'pill alert';
    } else {
      bAi.textContent = st.aiReady ? 'IA: Ativa' : 'IA: Indisponivel';
      bAi.className = st.aiReady ? 'pill ok' : 'pill';
    }
    const bSd = document.getElementById('badgeSd');
    bSd.textContent = st.sdReady ? `SD: ${st.sdFreeMB} MB livres` : ('SD: ' + (st.sdStatus || 'Ausente'));
    bSd.className = st.sdReady ? 'pill ok' : 'pill';

    document.getElementById('stPerson').textContent = st.personCount;
    document.getElementById('stScore').textContent = Math.round(st.bestScore * 100) + '%';
    document.getElementById('stMotion').textContent = st.motionPct.toFixed(1) + '%' + (st.motion ? ' (!)' : '');
    document.getElementById('stInfer').textContent = st.inferMs + ' ms';
    document.getElementById('stMem').textContent = `${(st.freePsram/1048576).toFixed(1)}M / ${Math.round(st.freeHeap/1024)}K`;
    document.getElementById('stPruned').textContent = st.sdPruned || 0;
    document.getElementById('stTg').textContent = st.tgSent;
    document.getElementById('stTgLast').textContent = st.tgLast;
    document.getElementById('stSdCnt').textContent = `${st.sdEvents} evt / ${st.sdTl} tl`;
    document.getElementById('stSdLast').textContent = st.sdLast || '--';
    document.getElementById('stHw').textContent = (st.relayOn ? 'Rele ON' : 'Rele OFF') + ' / ' + (st.roiEnabled ? 'ROI ON' : 'Tela');
    document.getElementById('stMqtt').textContent = st.mqttStatus || 'Desativado';
    const cfgMq = document.getElementById('cfgMqttSt');
    if (cfgMq) cfgMq.textContent = st.mqttStatus || 'Desativado';

    if (st.sdReady && st.sdTotalMB > 0) {
      const pct = Math.min(100, Math.round((st.sdUsedMB / st.sdTotalMB) * 100));
      document.getElementById('sdBarTxt').textContent = `${st.sdUsedMB} / ${st.sdTotalMB} MB (${pct}%)`;
      document.getElementById('sdBarFill').style.width = pct + '%';
    } else {
      document.getElementById('sdBarTxt').textContent = st.sdStatus || 'Ausente';
      document.getElementById('sdBarFill').style.width = '0%';
    }
    drawBoxes(st);
  } catch(e){}
}

// ================= Configuracoes NVS =================
async function loadConfig(){
  try {
    const c = await (await fetch('/api/config')).json();
    const setChk = (id, v) => { const e = document.getElementById(id); if (e) e.checked = !!v; };
    const setVal = (id, v) => { const e = document.getElementById(id); if (e && v !== undefined) e.value = v; };

    setChk('f_armed', c.armed);
    setChk('f_scheduleEnabled', c.scheduleEnabled);
    setVal('f_schedStartH', c.schedStartH);
    setVal('f_schedEndH', c.schedEndH);
    setChk('f_roiEnabled', c.roiEnabled);
    document.getElementById('cfgRoiTxt').textContent = c.roiEnabled
      ? `${Math.round(c.roiX1*100)}%,${Math.round(c.roiY1*100)}% ate ${Math.round(c.roiX2*100)}%,${Math.round(c.roiY2*100)}%`
      : 'Tela inteira';

    setChk('f_webAuthEnabled', c.webAuthEnabled);
    setVal('f_webUser', c.webUser || 'admin');
    setVal('f_wifiSsid', c.wifiSsid || '');
    setVal('f_tzOffsetH', String(c.tzOffsetH ?? -4));

    setChk('f_tgEnabled', c.tgEnabled);
    setVal('f_tgToken', c.tgToken || '');
    setVal('f_tgChatId', c.tgChatId || '');

    setChk('f_mqttEnabled', c.mqttEnabled);
    setVal('f_mqttHost', c.mqttHost || '');
    setVal('f_mqttPort', c.mqttPort || 1883);
    setVal('f_mqttUser', c.mqttUser || '');
    setVal('f_mqttPrefix', c.mqttPrefix || 's3cam_sentinela');

    setChk('f_relayEnabled', c.relayEnabled);
    setChk('f_relayActiveLow', c.relayActiveLow);
    setVal('f_relayPin', String(c.relayPin ?? 2));
    setVal('f_relayPulseSec', c.relayPulseSec ?? 5);

    setChk('f_motionEnabled', c.motionEnabled);
    setVal('f_motionThreshold', c.motionThreshold);
    setVal('f_motionTriggerPct', c.motionTriggerPct);
    setChk('f_aiEnabled', c.aiEnabled);
    setChk('f_aiOnlyOnMotion', c.aiOnlyOnMotion);
    setVal('f_aiScoreThr', c.aiScoreThr);
    setVal('f_aiConfirmFrames', c.aiConfirmFrames);
    setVal('f_alertCooldownSec', c.alertCooldownSec);

    setChk('f_sdSaveEvents', c.sdSaveEvents);
    setChk('f_aviEnabled', c.aviEnabled);
    setVal('f_aviDurationSec', c.aviDurationSec ?? 6);
    setVal('f_sdMaxFiles', c.sdMaxFiles);
    setVal('f_sdMinFreeMB', c.sdMinFreeMB);
    setChk('f_timelapseEnabled', c.timelapseEnabled);
    setVal('f_timelapseIntervalS', c.timelapseIntervalS);
    setVal('f_frameSize', c.frameSize);

    flipState.vflip = c.vflip ? 1 : 0;
    flipState.hmirror = c.hmirror ? 1 : 0;
  } catch(e){}
}

async function saveConfig(ev){
  ev.preventDefault();
  const fd = new URLSearchParams();
  const f = document.getElementById('cfgForm');
  for (const el of f.elements) {
    if (!el.name) continue;
    if (el.type === 'checkbox') fd.append(el.name, el.checked ? '1' : '0');
    else fd.append(el.name, el.value);
  }
  const msg = document.getElementById('cfgMsg');
  msg.textContent = 'Salvando...';
  try {
    const r = await fetch('/api/config', { method:'POST', body: fd.toString(), headers:{'Content-Type':'application/x-www-form-urlencoded'} });
    msg.textContent = await r.text();
    pollStatus();
  } catch(e){ msg.textContent = 'Erro: ' + e; }
}

loadConfig();
pollStatus();
setInterval(pollStatus, 1000);
</script>
</body>
</html>
)rawliteral";
