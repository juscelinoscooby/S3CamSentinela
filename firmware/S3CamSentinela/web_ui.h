#pragma once
#include <pgmspace.h>

// ============================================================
// Dashboard Web Moderno em Portugues (4 Menus + Sub-menus Config
// + Galeria com Miniaturas/Lightbox + Log de Alertas Data/Hora)
// ============================================================

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>S3-CAM Sentinela IA</title>
  <style>
    :root {
      --bg:#0b0f14; --side:#111720; --card:#161d27; --border:#273242;
      --txt:#e6edf3; --muted:#8b9bb0; --acc:#2ea043; --acc2:#3fb950;
      --warn:#d29922; --err:#f85149; --blue:#58a6ff;
    }
    * { box-sizing:border-box; }
    body { margin:0; font-family:system-ui,-apple-system,Segoe UI,sans-serif; background:var(--bg); color:var(--txt); min-height:100vh; display:flex; }

    /* Sidebar */
    aside { width:230px; background:var(--side); border-right:1px solid var(--border); padding:16px 12px; display:flex; flex-direction:column; gap:6px; flex-shrink:0; }
    .brand { padding:6px 10px 14px; border-bottom:1px solid var(--border); margin-bottom:6px; }
    .brand h1 { margin:0; font-size:1.08rem; letter-spacing:.2px; }
    .brand small { color:var(--muted); font-size:.76rem; }
    .nav-btn { display:flex; align-items:center; gap:9px; width:100%; text-align:left; padding:10px 12px; border-radius:8px; border:1px solid transparent; background:transparent; color:var(--muted); cursor:pointer; font-size:.9rem; font-weight:500; }
    .nav-btn:hover { background:#1a2230; color:var(--txt); }
    .nav-btn.active { background:#1c2a3a; color:#fff; border-color:#2f4c6e; }
    .side-foot { margin-top:auto; padding-top:12px; border-top:1px solid var(--border); font-size:.75rem; color:var(--muted); display:flex; flex-direction:column; gap:6px; }

    /* Main */
    main { flex:1; padding:16px 18px; min-width:0; max-width:1240px; }
    .topbar { display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between; gap:10px; margin-bottom:14px; }
    .pills { display:flex; gap:8px; flex-wrap:wrap; align-items:center; }
    .pill { font-size:.76rem; padding:4px 10px; border-radius:999px; background:#1b2330; border:1px solid var(--border); color:var(--muted); }
    .pill.ok { color:var(--acc2); border-color:#238636; }
    .pill.alert { color:#ff7b72; border-color:#da3633; background:#2d1215; }

    .view { display:none; }
    .view.active { display:block; }

    .grid-live { display:grid; grid-template-columns:1.55fr 1fr; gap:14px; }
    .card { background:var(--card); border:1px solid var(--border); border-radius:10px; padding:14px; }
    .card h2 { margin:0 0 10px; font-size:.98rem; color:#d5e0ec; display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px; }
    .stage { position:relative; width:100%; background:#000; border-radius:8px; overflow:hidden; border:1px solid var(--border); min-height:240px; }
    .stage img { width:100%; display:block; }
    .stage canvas { position:absolute; inset:0; width:100%; height:100%; pointer-events:none; }
    .bar { display:flex; flex-wrap:wrap; gap:8px; margin-top:10px; }

    button, select, input { font:inherit; border-radius:6px; border:1px solid var(--border); background:#1d2532; color:var(--txt); padding:7px 11px; }
    button { cursor:pointer; font-size:.85rem; }
    button:hover { background:#273244; }
    button.primary { background:#238636; border-color:#2ea043; color:#fff; }
    button.primary:hover { background:#2ea043; }
    button.danger { background:#5a1d22; border-color:#da3633; color:#ffdcd7; }
    button.danger:hover { background:#8e222a; }
    button.sm { padding:4px 9px; font-size:.76rem; }

    .stats { display:grid; grid-template-columns:1fr 1fr; gap:8px; }
    .stat { background:#0f141c; border:1px solid var(--border); border-radius:8px; padding:9px 10px; }
    .stat .k { font-size:.72rem; color:var(--muted); }
    .stat .v { font-size:.98rem; font-weight:600; margin-top:2px; }
    .prog-wrap { margin-top:10px; background:#0f141c; border:1px solid var(--border); border-radius:8px; padding:9px 10px; }
    .prog-bar { height:8px; background:#212a38; border-radius:999px; overflow:hidden; margin-top:6px; }
    .prog-fill { height:100%; background:linear-gradient(90deg,#2ea043,#58a6ff); width:0%; transition:width .3s; }

    /* Sub-tabs (Config & Filters) */
    .subtabs { display:flex; flex-wrap:wrap; gap:6px; margin-bottom:12px; border-bottom:1px solid var(--border); padding-bottom:10px; }
    .subtab { padding:6px 12px; border-radius:7px; border:1px solid var(--border); background:#111720; color:var(--muted); cursor:pointer; font-size:.83rem; }
    .subtab.active { background:#1f324a; color:#fff; border-color:#3a6496; }
    .subpane { display:none; }
    .subpane.active { display:grid; grid-template-columns:1fr 1fr; gap:12px; }

    label { display:flex; flex-direction:column; gap:4px; font-size:.82rem; color:var(--muted); }
    label.chk { flex-direction:row; align-items:center; gap:8px; color:var(--txt); padding-top:16px; }
    input[type=checkbox] { width:16px; height:16px; }
    .msg { font-size:.84rem; color:var(--blue); margin-top:8px; min-height:1.2em; }

    /* Galeria com Miniaturas */
    .gal-grid { display:grid; grid-template-columns:repeat(auto-fill, minmax(195px, 1fr)); gap:10px; margin-top:10px; }
    .thumb { background:#0f141c; border:1px solid var(--border); border-radius:8px; overflow:hidden; display:flex; flex-direction:column; }
    .thumb img { width:100%; height:130px; object-fit:cover; background:#000; cursor:pointer; display:block; }
    .thumb-meta { padding:8px; font-size:.76rem; display:flex; flex-direction:column; gap:5px; }
    .thumb-name { color:var(--txt); font-weight:500; word-break:break-all; }
    .thumb-acts { display:flex; gap:5px; justify-content:space-between; }

    /* Log de Alertas */
    .log-table { width:100%; border-collapse:collapse; font-size:.84rem; margin-top:8px; }
    .log-table th, .log-table td { text-align:left; padding:9px 10px; border-bottom:1px solid var(--border); }
    .log-table th { color:var(--muted); font-weight:600; font-size:.76rem; text-transform:uppercase; }
    .tag { display:inline-block; padding:2px 8px; border-radius:999px; font-size:.72rem; font-weight:600; }
    .tag.PESSOA { background:#2d1215; color:#ff7b72; border:1px solid #da3633; }
    .tag.TELEGRAM { background:#12263a; color:#79c0ff; border:1px solid #388bfd; }
    .tag.SD { background:#132a1d; color:#56d364; border:1px solid #2ea043; }
    .tag.SISTEMA { background:#252a33; color:#b1bac4; border:1px solid #484f58; }

    /* Lightbox */
    .modal { position:fixed; inset:0; background:rgba(0,0,0,.85); display:none; align-items:center; justify-content:center; z-index:99; padding:16px; }
    .modal.open { display:flex; }
    .modal-box { background:var(--card); border:1px solid var(--border); border-radius:10px; max-width:92vw; max-height:92vh; padding:12px; display:flex; flex-direction:column; gap:10px; }
    .modal-box img { max-width:86vw; max-height:74vh; border-radius:6px; object-fit:contain; background:#000; }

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
    <small>ESP32-S3 + IA PicoDet</small>
  </div>
  <button class="nav-btn active" data-view="live" onclick="switchView('live', this)">Ao Vivo</button>
  <button class="nav-btn" data-view="gallery" onclick="switchView('gallery', this)">Gerenciar Imagens</button>
  <button class="nav-btn" data-view="logs" onclick="switchView('logs', this)">Log de Alertas</button>
  <button class="nav-btn" data-view="config" onclick="switchView('config', this)">Configuracoes (NVS)</button>
  <div class="side-foot">
    <div><strong>Hora local:</strong> <span id="sideClock">--</span></div>
    <div><strong>IP:</strong> <span id="sideIp">--</span></div>
  </div>
</aside>

<main>
  <div class="topbar">
    <div class="pills">
      <span id="badgeAi" class="pill">IA: carregando...</span>
      <span id="badgeSd" class="pill">SD: --</span>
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
          <span style="font-size:.76rem;color:var(--muted)">Stream MJPEG + Caixas IA</span>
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
          <button onclick="doAction('save_sd')">Salvar no SD</button>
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
          <div class="stat"><div class="k">Fotos Sessao SD</div><div class="v" id="stSdCnt">0</div></div>
          <div class="stat"><div class="k">Rotacao SD (Apagadas)</div><div class="v" id="stPruned">0</div></div>
        </div>

        <div class="prog-wrap">
          <div style="display:flex;justify-content:space-between;font-size:.78rem">
            <span style="color:var(--muted)">Uso do MicroSD</span>
            <span id="sdBarTxt">--</span>
          </div>
          <div class="prog-bar"><div id="sdBarFill" class="prog-fill"></div></div>
        </div>

        <div style="margin-top:10px;font-size:.8rem;color:var(--muted);line-height:1.5">
          <div><strong>Ultimo Telegram:</strong> <span id="stTgLast">--</span></div>
          <div><strong>Ultima foto SD:</strong> <span id="stSdLast">--</span></div>
        </div>
      </div>
    </div>
  </section>

  <!-- ================= VIEW 2: GERENCIAR IMAGENS ================= -->
  <section id="view-gallery" class="view">
    <div class="card">
      <h2>
        <span>Galeria e Gerenciamento do MicroSD</span>
        <span style="display:flex;gap:6px;flex-wrap:wrap">
          <button class="sm" onclick="loadSdFiles()">Atualizar</button>
          <button class="sm" onclick="doAction('remount_sd')">Montar SD</button>
          <button class="sm danger" onclick="clearFolder('eventos')">Limpar Eventos</button>
          <button class="sm danger" onclick="clearFolder('timelapse')">Limpar Timelapse</button>
        </span>
      </h2>
      <div class="subtabs">
        <button class="subtab active" onclick="setGalFilter('all', this)">Todas</button>
        <button class="subtab" onclick="setGalFilter('eventos', this)">Eventos (Pessoas / Manual)</button>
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
        <button class="subtab" onclick="setLogFilter('SD', this)">MicroSD</button>
        <button class="subtab" onclick="setLogFilter('SISTEMA', this)">Sistema</button>
      </div>
      <div style="overflow-x:auto">
        <table class="log-table">
          <thead>
            <tr><th>Data e Hora</th><th>Tipo</th><th>Detalhes</th><th>Foto</th></tr>
          </thead>
          <tbody id="logBody">
            <tr><td colspan="4" style="color:var(--muted)">Carregando historico...</td></tr>
          </tbody>
        </table>
      </div>
    </div>
  </section>

  <!-- ================= VIEW 4: CONFIGURACOES (SUB-MENUS) ================= -->
  <section id="view-config" class="view">
    <div class="card">
      <h2>Configuracoes Salvas na NVS</h2>
      <div class="subtabs">
        <button class="subtab active" onclick="switchCfgTab('ia', this)">1. IA &amp; Movimento</button>
        <button class="subtab" onclick="switchCfgTab('tg', this)">2. Telegram</button>
        <button class="subtab" onclick="switchCfgTab('sd', this)">3. MicroSD &amp; Timelapse</button>
        <button class="subtab" onclick="switchCfgTab('net', this)">4. Rede &amp; Relogio</button>
        <button class="subtab" onclick="switchCfgTab('sec', this)">5. Login &amp; Seguranca</button>
      </div>

      <form id="cfgForm" onsubmit="saveConfig(event)">
        <!-- Sub-menu 1: IA & Movimento -->
        <div id="cfg-ia" class="subpane active">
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

        <!-- Sub-menu 2: Telegram -->
        <div id="cfg-tg" class="subpane">
          <label class="chk"><input type="checkbox" name="tgEnabled" id="f_tgEnabled"> Ativar Alertas Automaticos no Telegram</label>
          <label>Cooldown entre Alertas (segundos)<input name="alertCooldownSec" id="f_alertCooldownSec" type="number" min="5" max="3600"></label>
          <label>Telegram Bot Token<input name="tgToken" id="f_tgToken" placeholder="123456:ABC..."></label>
          <label>Telegram Chat ID<input name="tgChatId" id="f_tgChatId" placeholder="Ex: 123456789"></label>
          <div style="display:flex;gap:8px;align-items:flex-end">
            <button type="button" onclick="doAction('detect_tg')" style="flex:1">Detectar Chat ID</button>
            <button type="button" onclick="doAction('test_tg')" style="flex:1">Testar Telegram</button>
          </div>
        </div>

        <!-- Sub-menu 3: MicroSD & Timelapse -->
        <div id="cfg-sd" class="subpane">
          <label class="chk"><input type="checkbox" name="sdSaveEvents" id="f_sdSaveEvents"> Salvar foto no SD ao detectar pessoa</label>
          <label class="chk"><input type="checkbox" name="timelapseEnabled" id="f_timelapseEnabled"> Ativar Timelapse no MicroSD</label>
          <label>Limite de fotos por pasta (FIFO)<input name="sdMaxFiles" id="f_sdMaxFiles" type="number" min="20" max="5000"></label>
          <label>Espaco minimo livre no SD (MB)<input name="sdMinFreeMB" id="f_sdMinFreeMB" type="number" min="50" max="10000"></label>
          <label>Intervalo Timelapse (segundos)<input name="timelapseIntervalS" id="f_timelapseIntervalS" type="number" min="10" max="86400"></label>
          <div style="display:flex;align-items:flex-end">
            <button type="button" onclick="doAction('remount_sd')" style="width:100%">Remontar MicroSD</button>
          </div>
        </div>

        <!-- Sub-menu 4: Rede & Relogio -->
        <div id="cfg-net" class="subpane">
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

        <!-- Sub-menu 5: Seguranca & Login -->
        <div id="cfg-sec" class="subpane">
          <label class="chk"><input type="checkbox" name="webAuthEnabled" id="f_webAuthEnabled"> Exigir Login (HTTP Basic Auth)</label>
          <div></div>
          <label>Usuario de Login<input name="webUser" id="f_webUser" placeholder="admin"></label>
          <label>Nova Senha (vazio mantem atual)<input name="webPass" id="f_webPass" type="password" placeholder="Deixe vazio para manter"></label>
        </div>

        <div class="bar" style="margin-top:16px;padding-top:12px;border-top:1px solid var(--border);justify-content:space-between;align-items:center">
          <span id="cfgMsg" class="msg" style="margin:0"></span>
          <button type="submit" class="primary" style="min-width:210px">Salvar Configuracoes na NVS</button>
        </div>
      </form>
    </div>
  </section>
</main>

<!-- Modal Lightbox para ampliar imagens -->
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
let allSdFiles = [];
let galFilter = 'all';
let allLogs = [];
let logFilter = 'ALL';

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

async function doAction(act){
  setMsg('Executando ' + act + '...');
  try {
    const r = await fetch('/api/action?cmd=' + act, { method:'POST' });
    setMsg(await r.text());
    setTimeout(pollStatus, 900);
    if (act === 'save_sd' || act === 'remount_sd') setTimeout(loadSdFiles, 1400);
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

function openModal(path){
  const url = '/sd/file?path=' + encodeURIComponent(path);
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
  if (!confirm('Apagar TODAS as fotos da pasta /' + folder + '?')) return;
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
  const list = allSdFiles.filter(f => galFilter === 'all' || f.path.startsWith('/' + galFilter + '/'));
  document.getElementById('galInfo').textContent = `Mostrando ${list.length} foto(s) mais recentes.`;
  const grid = document.getElementById('galGrid');
  if (!list.length) {
    grid.innerHTML = '<div style="color:var(--muted);font-size:.84rem;padding:12px 0">Nenhuma foto encontrada neste filtro.</div>';
    return;
  }
  grid.innerHTML = list.map(f => {
    const url = '/sd/file?path=' + encodeURIComponent(f.path);
    const shortName = f.path.split('/').pop();
    const folder = f.path.startsWith('/eventos/') ? 'Evento' : 'Timelapse';
    return `<div class="thumb">
      <img src="${url}" loading="lazy" onclick="openModal('${f.path}')" alt="${shortName}">
      <div class="thumb-meta">
        <div class="thumb-name">${shortName}</div>
        <div style="color:var(--muted)">${folder} &middot; ${Math.round(f.size/1024)} KB</div>
        <div class="thumb-acts">
          <button class="sm" onclick="openModal('${f.path}')">Ver</button>
          <a href="${url}" download="${shortName}"><button class="sm" type="button">Baixar</button></a>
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
  tb.innerHTML = list.map(x => `<tr>
    <td style="white-space:nowrap;color:var(--muted)">${x.dt}</td>
    <td><span class="tag ${x.type}">${x.type}</span></td>
    <td>${x.detail}</td>
    <td>${x.photo ? `<button class="sm" onclick="openModal('${x.photo}')">Ver Foto</button>` : '--'}</td>
  </tr>`).join('');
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

function drawBoxes(st){
  const w = img.clientWidth || 640, h = img.clientHeight || 480;
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  ctx.clearRect(0,0,w,h);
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

async function pollStatus(){
  try {
    const st = await (await fetch('/api/status')).json();
    if (st.streamKey && !streamStarted && !streamKey) {
      streamKey = st.streamKey;
      startStream();
    } else if (st.streamKey) {
      streamKey = st.streamKey;
    }
    document.getElementById('sideIp').textContent = (st.apMode ? 'AP ' : '') + st.ip;
    document.getElementById('sideClock').textContent = st.now || '--';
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

async function loadConfig(){
  try {
    const c = await (await fetch('/api/config')).json();
    document.getElementById('f_webAuthEnabled').checked = !!c.webAuthEnabled;
    document.getElementById('f_webUser').value = c.webUser || 'admin';
    document.getElementById('f_wifiSsid').value = c.wifiSsid || '';
    document.getElementById('f_tzOffsetH').value = String(c.tzOffsetH ?? -4);
    document.getElementById('f_tgEnabled').checked = !!c.tgEnabled;
    document.getElementById('f_tgToken').value = c.tgToken || '';
    document.getElementById('f_tgChatId').value = c.tgChatId || '';
    document.getElementById('f_motionEnabled').checked = !!c.motionEnabled;
    document.getElementById('f_motionThreshold').value = c.motionThreshold;
    document.getElementById('f_motionTriggerPct').value = c.motionTriggerPct;
    document.getElementById('f_aiEnabled').checked = !!c.aiEnabled;
    document.getElementById('f_aiOnlyOnMotion').checked = !!c.aiOnlyOnMotion;
    document.getElementById('f_aiScoreThr').value = c.aiScoreThr;
    document.getElementById('f_aiConfirmFrames').value = c.aiConfirmFrames;
    document.getElementById('f_alertCooldownSec').value = c.alertCooldownSec;
    document.getElementById('f_sdSaveEvents').checked = !!c.sdSaveEvents;
    document.getElementById('f_sdMaxFiles').value = c.sdMaxFiles;
    document.getElementById('f_sdMinFreeMB').value = c.sdMinFreeMB;
    document.getElementById('f_timelapseEnabled').checked = !!c.timelapseEnabled;
    document.getElementById('f_timelapseIntervalS').value = c.timelapseIntervalS;
    document.getElementById('f_frameSize').value = c.frameSize;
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
  } catch(e){ msg.textContent = 'Erro: ' + e; }
}

loadConfig();
pollStatus();
setInterval(pollStatus, 1000);
</script>
</body>
</html>
)rawliteral";
