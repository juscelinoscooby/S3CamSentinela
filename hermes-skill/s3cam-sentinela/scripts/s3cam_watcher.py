#!/usr/bin/env python3
"""
Vigia Proativo S3CamSentinela -> Hermes Agent (WhatsApp / Telegram).

Monitora http://<host>/api/status em segundo plano.
Quando a IA PicoDet da ESP32-S3-CAM confirma uma pessoa:
  1. Baixa a foto JPEG atual (/capture)
  2. (Opcional: --describe) Pede ao Hermes para descrever a cena visualmente
  3. Envia alerta + foto via `hermes send -t <target>` (WhatsApp / Telegram)
"""

import argparse
import base64
import glob
import json
import os
import signal
import subprocess
import sys
import time
import urllib.error
import urllib.request

LOCALAPPDATA = os.environ.get("LOCALAPPDATA", os.path.expanduser("~"))
HERMES_EXE = os.path.join(LOCALAPPDATA, "hermes", "bin", "hermes.exe")
IMG_DIR = os.path.join(LOCALAPPDATA, "hermes", "images", "s3cam_alerts")
STATE_DIR = os.path.join(LOCALAPPDATA, "hermes", "skills", "s3cam-sentinela", "state")
PID_FILE = os.path.join(STATE_DIR, "watcher.pid")
STATE_FILE = os.path.join(STATE_DIR, "watcher_state.json")
LOG_FILE = os.path.join(STATE_DIR, "watcher.log")
AUTH_HEADER = ""

running = True


def handle_stop(signum, frame):
    global running
    running = False


def log(msg: str) -> None:
    ts = time.strftime("%Y-%m-%d %H:%M:%S")
    line = f"[{ts}] {msg}"
    print(line, flush=True)
    try:
        os.makedirs(STATE_DIR, exist_ok=True)
        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(line + "\n")
    except OSError:
        pass


def save_state(state: dict) -> None:
    try:
        os.makedirs(STATE_DIR, exist_ok=True)
        with open(STATE_FILE, "w", encoding="utf-8") as f:
            json.dump(state, f, ensure_ascii=False, indent=2)
    except OSError:
        pass


def http_get(url: str, timeout: float = 6.0) -> bytes:
    headers = {"Authorization": AUTH_HEADER} if AUTH_HEADER else {}
    req = urllib.request.Request(url, headers=headers, method="GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read()


def prune_old_images(max_keep: int = 50) -> None:
    files = sorted(glob.glob(os.path.join(IMG_DIR, "alerta_*.jpg")), key=os.path.getmtime)
    for old in files[:-max_keep]:
        try:
            os.remove(old)
        except OSError:
            pass


def capture_alert_photo(base: str) -> str:
    os.makedirs(IMG_DIR, exist_ok=True)
    jpg = http_get(f"{base}/capture", timeout=10.0)
    ts = time.strftime("%Y%m%d_%H%M%S")
    path = os.path.abspath(os.path.join(IMG_DIR, f"alerta_{ts}.jpg"))
    with open(path, "wb") as f:
        f.write(jpg)
    prune_old_images(50)
    return path


def describe_with_hermes(photo_path: str) -> str:
    if not os.path.exists(HERMES_EXE):
        return ""
    prompt = (
        f"Analise brevemente em 1 frase curta em portugues a imagem de camera de seguranca em {photo_path}. "
        "Diga apenas o que voce ve (quantas pessoas, o que fazem)."
    )
    try:
        proc = subprocess.run(
            [HERMES_EXE, "-z", prompt],
            capture_output=True,
            text=True,
            timeout=35,
            encoding="utf-8",
            errors="replace",
        )
        out = (proc.stdout or "").strip()
        if proc.returncode == 0 and out:
            # Pega a ultima linha util
            lines = [l.strip() for l in out.splitlines() if l.strip()]
            return lines[-1][:240] if lines else ""
    except Exception as e:
        log(f"Aviso ao descrever com Hermes: {e}")
    return ""


def send_via_hermes(targets: list[str], message: str, photo_path: str, dry_run: bool = False) -> list[dict]:
    full_msg = f"{message}\nMEDIA:{photo_path}"
    results = []
    for target in targets:
        target = target.strip()
        if not target:
            continue
        if dry_run:
            log(f"[DRY-RUN] hermes send -t {target} :: {full_msg}")
            results.append({"target": target, "ok": True, "dry_run": True})
            continue
        try:
            proc = subprocess.run(
                [HERMES_EXE, "send", "-t", target, full_msg],
                capture_output=True,
                text=True,
                timeout=30,
                encoding="utf-8",
                errors="replace",
            )
            ok = proc.returncode == 0
            detail = (proc.stdout or proc.stderr or "").strip()
            log(f"Envio [{target}] ok={ok}: {detail}")
            results.append({"target": target, "ok": ok, "detail": detail[:200]})
        except Exception as e:
            log(f"Erro ao enviar para [{target}]: {e}")
            results.append({"target": target, "ok": False, "detail": str(e)})
    return results


def main() -> None:
    p = argparse.ArgumentParser(description="Vigia proativo S3CamSentinela -> Hermes Agent")
    p.add_argument("--host", default=os.environ.get("S3CAM_HOST", "192.168.1.100"))
    p.add_argument("--user", default=os.environ.get("S3CAM_USER", "admin"))
    p.add_argument("--password", default=os.environ.get("S3CAM_PASS", "sentinela123"))
    p.add_argument("--targets", default="whatsapp", help="Destinos separados por virgula (ex: whatsapp,telegram:SEU_CHAT_ID)")
    p.add_argument("--interval", type=float, default=1.5, help="Intervalo de polling em segundos")
    p.add_argument("--min-score", type=float, default=0.72, help="Confianca minima da IA PicoDet (0.30..0.95)")
    p.add_argument("--confirm", type=int, default=2, help="Leituras consecutivas com pessoa antes de alertar")
    p.add_argument("--cooldown", type=int, default=60, help="Intervalo minimo entre alertas em segundos")
    p.add_argument("--describe", action="store_true", help="Usar Hermes LLM para descrever a foto antes de enviar")
    p.add_argument("--dry-run", action="store_true", help="Simula envio sem disparar mensagem real")
    p.add_argument("--test-once", action="store_true", help="Envia 1 alerta de teste agora e encerra")
    args = p.parse_args()
    global AUTH_HEADER
    if args.user:
        tok = base64.b64encode(f"{args.user}:{args.password}".encode("utf-8")).decode("ascii")
        AUTH_HEADER = f"Basic {tok}"

    base = args.host if args.host.startswith("http") else f"http://{args.host}"
    targets = [t.strip() for t in args.targets.split(",") if t.strip()]

    signal.signal(signal.SIGTERM, handle_stop)
    signal.signal(signal.SIGINT, handle_stop)

    if args.test_once:
        st = json.loads(http_get(f"{base}/api/status").decode("utf-8", errors="replace"))
        photo = capture_alert_photo(base)
        now_str = time.strftime("%H:%M:%S")
        msg = (
            f"Teste do Vigia S3-CAM Sentinela ({now_str})\n"
            f"IA PicoDet: {st.get('personCount', 0)} pessoa(s) ({int(st.get('bestScore', 0)*100)}%) | "
            f"Movimento: {st.get('motionPct', 0):.1f}% | SD: {st.get('sdStatus', '--')}"
        )
        res = send_via_hermes(targets, msg, photo, dry_run=args.dry_run)
        print(json.dumps({"photo": photo, "results": res}, ensure_ascii=False, indent=2))
        return

    os.makedirs(STATE_DIR, exist_ok=True)
    with open(PID_FILE, "w", encoding="utf-8") as f:
        f.write(str(os.getpid()))

    state = {
        "pid": os.getpid(),
        "running": True,
        "host": base,
        "targets": targets,
        "min_score": args.min_score,
        "confirm": args.confirm,
        "cooldown": args.cooldown,
        "describe": args.describe,
        "started_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        "alerts_sent": 0,
        "last_alert_at": None,
        "last_photo": None,
        "last_error": None,
    }
    save_state(state)
    log(f"Vigia iniciado (PID={os.getpid()}) | camera={base} | targets={targets} | min_score={args.min_score} | cooldown={args.cooldown}s")

    hits = 0
    last_alert_ts = 0.0

    try:
        while running:
            try:
                st = json.loads(http_get(f"{base}/api/status", timeout=5.0).decode("utf-8", errors="replace"))
                state["last_error"] = None
                pcount = int(st.get("personCount", 0))
                score = float(st.get("bestScore", 0.0))
                motion_pct = float(st.get("motionPct", 0.0))

                if pcount > 0 and score >= args.min_score:
                    hits += 1
                else:
                    hits = 0

                now = time.time()
                if hits >= args.confirm and (now - last_alert_ts >= args.cooldown):
                    last_alert_ts = now
                    hits = 0
                    photo = capture_alert_photo(base)
                    now_str = time.strftime("%H:%M:%S")
                    msg = (
                        f"Alerta S3-CAM Sentinela ({now_str})\n"
                        f"Pessoa detectada pela IA: {pcount} ({int(score * 100)}%) | Movimento: {motion_pct:.1f}%"
                    )
                    if args.describe:
                        desc = describe_with_hermes(photo)
                        if desc:
                            msg += f"\nVisao Hermes: {desc}"

                    results = send_via_hermes(targets, msg, photo, dry_run=args.dry_run)
                    state["alerts_sent"] += 1
                    state["last_alert_at"] = time.strftime("%Y-%m-%d %H:%M:%S")
                    state["last_photo"] = photo
                    state["last_delivery"] = results
                    save_state(state)

            except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as e:
                state["last_error"] = str(e)
                save_state(state)
                log(f"Camera indisponivel temporariamente: {e}")

            time.sleep(args.interval)
    finally:
        state["running"] = False
        save_state(state)
        if os.path.exists(PID_FILE):
            try:
                os.remove(PID_FILE)
            except OSError:
                pass
        log("Vigia encerrado.")


if __name__ == "__main__":
    main()
