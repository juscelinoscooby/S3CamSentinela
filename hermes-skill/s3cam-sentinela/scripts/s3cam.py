#!/usr/bin/env python3
"""
CLI cliente v2.0 para a camera S3CamSentinela (ESP32-S3-CAM + IA PicoDet).
Usa apenas biblioteca padrao do Python (zero dependencias externas).
"""

import argparse
import base64
import json
import os
import signal
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

DEFAULT_HOST = os.environ.get("S3CAM_HOST", "192.168.1.100")
DEFAULT_USER = os.environ.get("S3CAM_USER", "admin")
DEFAULT_PASS = os.environ.get("S3CAM_PASS", "sentinela123")
AUTH_HEADER = ""
LOCALAPPDATA = os.environ.get("LOCALAPPDATA", os.path.expanduser("~"))
DEFAULT_IMG_DIR = os.path.join(LOCALAPPDATA, "hermes", "images")
SKILL_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WATCHER_SCRIPT = os.path.join(SKILL_DIR, "scripts", "s3cam_watcher.py")
STATE_DIR = os.path.join(SKILL_DIR, "state")
PID_FILE = os.path.join(STATE_DIR, "watcher.pid")
STATE_FILE = os.path.join(STATE_DIR, "watcher_state.json")


def http_get(url: str, timeout: float = 8.0) -> bytes:
    headers = {"Authorization": AUTH_HEADER} if AUTH_HEADER else {}
    req = urllib.request.Request(url, headers=headers, method="GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read()


def http_post(url: str, data: bytes | None = None, content_type: str | None = None, timeout: float = 8.0) -> bytes:
    headers = {"Authorization": AUTH_HEADER} if AUTH_HEADER else {}
    if content_type:
        headers["Content-Type"] = content_type
    req = urllib.request.Request(url, data=data or b"", headers=headers, method="POST")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read()


def cmd_status(base: str) -> None:
    raw = http_get(f"{base}/api/status")
    st = json.loads(raw.decode("utf-8", errors="replace"))
    print(json.dumps(st, ensure_ascii=False, indent=2))


def cmd_snapshot(base: str, out_path: str | None) -> None:
    jpg = http_get(f"{base}/capture", timeout=10.0)
    if not out_path:
        os.makedirs(DEFAULT_IMG_DIR, exist_ok=True)
        ts = time.strftime("%Y%m%d_%H%M%S")
        out_path = os.path.join(DEFAULT_IMG_DIR, f"s3cam_{ts}.jpg")
    else:
        parent = os.path.dirname(os.path.abspath(out_path))
        if parent:
            os.makedirs(parent, exist_ok=True)

    with open(out_path, "wb") as f:
        f.write(jpg)

    abs_path = os.path.abspath(out_path)
    print(f"OK: foto capturada ({len(jpg)} bytes)")
    print(f"PATH: {abs_path}")
    print(f"MEDIA:{abs_path}")


def cmd_action(base: str, action: str, wait_status: bool = False) -> None:
    res = http_post(f"{base}/api/action?cmd={urllib.parse.quote(action)}")
    print(res.decode("utf-8", errors="replace"))
    if wait_status:
        time.sleep(1.0)
        cmd_status(base)


def cmd_arm(base: str, armed: bool) -> None:
    val = 1 if armed else 0
    res = http_post(f"{base}/api/arm?val={val}")
    print(res.decode("utf-8", errors="replace"))


def cmd_relay(base: str, state: str) -> None:
    res = http_post(f"{base}/api/relay?state={urllib.parse.quote(state)}")
    print(res.decode("utf-8", errors="replace"))


def cmd_logs(base: str, limit: int) -> None:
    raw = http_get(f"{base}/api/logs")
    logs = json.loads(raw.decode("utf-8", errors="replace"))
    print(json.dumps(logs[:limit], ensure_ascii=False, indent=2))


def cmd_config(base: str) -> None:
    raw = http_get(f"{base}/api/config")
    cfg = json.loads(raw.decode("utf-8", errors="replace"))
    if cfg.get("tgToken"):
        cfg["tgToken"] = "***configurado***"
    print(json.dumps(cfg, ensure_ascii=False, indent=2))


def cmd_set(base: str, pairs: list[str]) -> None:
    cur = json.loads(http_get(f"{base}/api/config").decode("utf-8", errors="replace"))
    form: dict[str, str] = {}
    for k, v in cur.items():
        if isinstance(v, bool):
            form[k] = "1" if v else "0"
        else:
            form[k] = str(v)

    for item in pairs:
        if "=" not in item:
            raise SystemExit(f"Formato invalido (use chave=valor): {item}")
        k, v = item.split("=", 1)
        form[k.strip()] = v.strip()

    body = urllib.parse.urlencode(form).encode("utf-8")
    res = http_post(f"{base}/api/config", data=body, content_type="application/x-www-form-urlencoded")
    print(res.decode("utf-8", errors="replace"))


def cmd_flip(base: str, var: str, val: int) -> None:
    res = http_get(f"{base}/api/control?var={urllib.parse.quote(var)}&val={val}")
    print(res.decode("utf-8", errors="replace"))


def cmd_list_sd(base: str) -> None:
    raw = http_get(f"{base}/api/sd")
    files = json.loads(raw.decode("utf-8", errors="replace"))
    print(json.dumps(files, ensure_ascii=False, indent=2))


def is_pid_running(pid: int) -> bool:
    if pid <= 0:
        return False
    try:
        if os.name == "nt":
            out = subprocess.check_output(
                ["tasklist", "/FI", f"PID eq {pid}", "/NH"],
                text=True,
                stderr=subprocess.DEVNULL,
            )
            return str(pid) in out
        os.kill(pid, 0)
        return True
    except Exception:
        return False


def get_running_watcher_pid() -> int | None:
    if not os.path.exists(PID_FILE):
        return None
    try:
        pid = int(open(PID_FILE, encoding="utf-8").read().strip())
        return pid if is_pid_running(pid) else None
    except Exception:
        return None


def cmd_watcher_start(
    host: str,
    user: str,
    password: str,
    targets: str,
    cooldown: int,
    min_score: float,
    describe: bool,
    faces_dir: str | None,
    ignore_known: bool,
) -> None:
    existing = get_running_watcher_pid()
    if existing:
        print(f"Vigia ja esta rodando (PID={existing}). Use watcher-stop antes de reiniciar.")
        return
    os.makedirs(STATE_DIR, exist_ok=True)
    cmd = [
        sys.executable,
        WATCHER_SCRIPT,
        "--host", host,
        "--user", user,
        "--password", password,
        "--targets", targets,
        "--cooldown", str(cooldown),
        "--min-score", str(min_score),
    ]
    if describe:
        cmd.append("--describe")
    if faces_dir:
        cmd.extend(["--faces-dir", faces_dir])
    if ignore_known:
        cmd.append("--ignore-known")

    creationflags = 0
    if os.name == "nt":
        creationflags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_NO_WINDOW

    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        creationflags=creationflags,
        close_fds=True,
    )
    time.sleep(1.0)
    print(f"OK: Vigia proativo iniciado em segundo plano (PID={proc.pid}) | targets={targets} | cooldown={cooldown}s")


def cmd_watcher_stop() -> None:
    pid = get_running_watcher_pid()
    if not pid:
        print("Vigia nao esta em execucao.")
        if os.path.exists(PID_FILE):
            os.remove(PID_FILE)
        return
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True)
    else:
        os.kill(pid, signal.SIGTERM)
    if os.path.exists(PID_FILE):
        try:
            os.remove(PID_FILE)
        except OSError:
            pass
    print(f"OK: Vigia encerrado (PID={pid}).")


def cmd_watcher_status() -> None:
    pid = get_running_watcher_pid()
    info = {"running": pid is not None, "pid": pid}
    if os.path.exists(STATE_FILE):
        try:
            st = json.load(open(STATE_FILE, encoding="utf-8"))
            st["running"] = pid is not None
            info = st
        except Exception:
            pass
    print(json.dumps(info, ensure_ascii=False, indent=2))


def main() -> None:
    p = argparse.ArgumentParser(description="Cliente CLI v2.0 da S3CamSentinela (ESP32-S3-CAM)")
    p.add_argument("--host", default=DEFAULT_HOST, help=f"IP ou host da camera (padrao: {DEFAULT_HOST})")
    p.add_argument("--user", default=DEFAULT_USER, help="Usuario HTTP Basic Auth")
    p.add_argument("--password", default=DEFAULT_PASS, help="Senha HTTP Basic Auth")
    sub = p.add_subparsers(dest="cmd", required=True)

    sub.add_parser("status", help="Exibe telemetria em tempo real (IA, armado, ROI, MQTT, SD)")

    p_snap = sub.add_parser("snapshot", help="Captura foto JPEG da camera")
    p_snap.add_argument("output", nargs="?", default=None, help="Caminho de saida opcional (.jpg)")

    sub.add_parser("arm", help="Arma a camera (ativa alertas, rele e gravacao AVI)")
    sub.add_parser("disarm", help="Desarma a camera (pausa alertas mantendo video ao vivo)")

    p_rel = sub.add_parser("relay", help="Controla a saida fisica de Rele/Buzzer/Refletor")
    p_rel.add_argument("state", nargs="?", default="pulse", choices=["on", "off", "pulse"])

    sub.add_parser("rec-avi", help="Grava um clipe curto AVI (MJPEG) no MicroSD")

    p_logs = sub.add_parser("logs", help="Exibe os ultimos registros do log de alertas com data/hora")
    p_logs.add_argument("--limit", type=int, default=20, help="Quantidade maxima de registros")

    sub.add_parser("run-ai", help="Dispara inferencia IA PicoDet agora e retorna status")
    sub.add_parser("save-sd", help="Salva uma foto manual no cartao MicroSD")
    sub.add_parser("remount-sd", help="Tenta montar o cartao MicroSD sem reiniciar")
    sub.add_parser("list-sd", help="Lista fotos e clipes AVI salvos no MicroSD")
    sub.add_parser("detect-tg", help="Auto-detecta Chat ID do Telegram via getUpdates")
    sub.add_parser("test-tg", help="Envia foto de teste no Telegram")
    sub.add_parser("config", help="Exibe configuracoes atuais salvas na NVS")

    p_set = sub.add_parser("set", help="Altera configuracoes na NVS (ex: aiScoreThr=0.60)")
    p_set.add_argument("pairs", nargs="+", help="Pares chave=valor")

    p_flip = sub.add_parser("flip", help="Inverte/espelha imagem")
    p_flip.add_argument("axis", choices=["vflip", "hmirror"])
    p_flip.add_argument("value", type=int, choices=[0, 1])

    p_ws = sub.add_parser("watcher-start", help="Inicia o vigia proativo em segundo plano")
    p_ws.add_argument("--targets", default="whatsapp", help="Destinos Hermes (ex: whatsapp)")
    p_ws.add_argument("--cooldown", type=int, default=60, help="Cooldown entre alertas (s)")
    p_ws.add_argument("--min-score", type=float, default=0.72, help="Confianca minima da IA")
    p_ws.add_argument("--describe", action="store_true", help="Analise visual inteligente com Hermes")
    p_ws.add_argument("--faces-dir", default=None, help="Pasta com fotos de pessoas conhecidas (ex: juscelino.jpg)")
    p_ws.add_argument("--ignore-known", action="store_true", help="Silenciar alerta quando reconhecer pessoa conhecida")

    sub.add_parser("watcher-stop", help="Para o vigia proativo")
    sub.add_parser("watcher-status", help="Exibe status do vigia proativo")

    args = p.parse_args()
    global AUTH_HEADER
    if args.user:
        tok = base64.b64encode(f"{args.user}:{args.password}".encode("utf-8")).decode("ascii")
        AUTH_HEADER = f"Basic {tok}"
    base = args.host if args.host.startswith("http") else f"http://{args.host}"

    try:
        if args.cmd == "status":
            cmd_status(base)
        elif args.cmd == "snapshot":
            cmd_snapshot(base, args.output)
        elif args.cmd == "arm":
            cmd_arm(base, True)
        elif args.cmd == "disarm":
            cmd_arm(base, False)
        elif args.cmd == "relay":
            cmd_relay(base, args.state)
        elif args.cmd == "rec-avi":
            cmd_action(base, "rec_avi")
        elif args.cmd == "logs":
            cmd_logs(base, args.limit)
        elif args.cmd == "run-ai":
            cmd_action(base, "run_ai", wait_status=True)
        elif args.cmd == "save-sd":
            cmd_action(base, "save_sd")
        elif args.cmd == "remount-sd":
            cmd_action(base, "remount_sd", wait_status=True)
        elif args.cmd == "list-sd":
            cmd_list_sd(base)
        elif args.cmd == "detect-tg":
            cmd_action(base, "detect_tg")
        elif args.cmd == "test-tg":
            cmd_action(base, "test_tg")
        elif args.cmd == "config":
            cmd_config(base)
        elif args.cmd == "set":
            cmd_set(base, args.pairs)
        elif args.cmd == "flip":
            cmd_flip(base, args.axis, args.value)
        elif args.cmd == "watcher-start":
            cmd_watcher_start(
                args.host,
                args.user,
                args.password,
                args.targets,
                args.cooldown,
                args.min_score,
                args.describe,
                args.faces_dir,
                args.ignore_known,
            )
        elif args.cmd == "watcher-stop":
            cmd_watcher_stop()
        elif args.cmd == "watcher-status":
            cmd_watcher_status()
    except urllib.error.URLError as e:
        print(f"ERRO de conexao com a camera ({base}): {e}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
