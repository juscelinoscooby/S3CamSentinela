#!/usr/bin/env python3
"""
Vigia Proativo v2.0 S3CamSentinela -> Hermes Agent (WhatsApp / Telegram).

Monitora http://<host>/api/status em segundo plano respeitando o Modo Armado + Agenda.
Quando a IA PicoDet da ESP32-S3-CAM confirma uma pessoa:
  1. Baixa a foto JPEG atual (/capture)
  2. (Opcional: --describe / --faces-dir) Usa a visao do Hermes para descrever a cena
     e diferenciar pessoa CONHECIDA (fotos em --faces-dir) vs DESCONHECIDA
  3. (Opcional: --ignore-known) Silencia o alerta se reconhecer pessoa conhecida
  4. Envia alerta + foto via `hermes send -t <target>`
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
DEFAULT_FACES_DIR = os.path.join(LOCALAPPDATA, "hermes", "skills", "s3cam-sentinela", "faces")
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


def list_reference_faces(faces_dir: str | None) -> list[tuple[str, str]]:
    if not faces_dir or not os.path.isdir(faces_dir):
        return []
    refs = []
    for ext in ("*.jpg", "*.jpeg", "*.png"):
        for fp in sorted(glob.glob(os.path.join(faces_dir, ext))):
            name = os.path.splitext(os.path.basename(fp))[0]
            refs.append((name, os.path.abspath(fp)))
    return refs[:6]


def analyze_with_hermes(photo_path: str, faces_dir: str | None) -> tuple[bool, str, str]:
    """
    Retorna (is_known, known_name, description).
    Se houver fotos de referencia em faces_dir, pede ao Hermes para comparar e classificar
    CONHECIDO:<nome> vs DESCONHECIDO, alem de descrever a cena em 1 frase curta.
    """
    if not os.path.exists(HERMES_EXE):
        return False, "", ""

    refs = list_reference_faces(faces_dir)
    if refs:
        ref_txt = "; ".join([f"{name} ({fp})" for name, fp in refs])
        prompt = (
            f"Compare a foto da camera de seguranca em {photo_path} com as fotos de pessoas conhecidas: {ref_txt}. "
            "Responda em EXATAMENTE 1 linha no formato:\n"
            "CONHECIDO: <nome> | <descricao curta em portugues do que esta fazendo>\n"
            "ou\n"
            "DESCONHECIDO | <descricao curta em portugues do que voce ve na cena>"
        )
    else:
        prompt = (
            f"Analise brevemente em 1 frase curta em portugues a foto de camera de seguranca em {photo_path}. "
            "Diga apenas o que voce ve (quantas pessoas, vestimenta/objetos e o que fazem)."
        )

    try:
        proc = subprocess.run(
            [HERMES_EXE, "-z", prompt],
            capture_output=True,
            text=True,
            timeout=45,
            encoding="utf-8",
            errors="replace",
        )
        out = (proc.stdout or "").strip()
        if proc.returncode == 0 and out:
            lines = [l.strip() for l in out.splitlines() if l.strip()]
            ans = lines[-1][:260] if lines else ""
            upper = ans.upper()
            if upper.startswith("CONHECIDO:"):
                rest = ans[len("CONHECIDO:"):].strip()
                parts = [p.strip() for p in rest.split("|", 1)]
                name = parts[0]
                desc = parts[1] if len(parts) > 1 else f"Pessoa conhecida ({name})"
                return True, name, desc
            if upper.startswith("DESCONHECIDO"):
                parts = [p.strip() for p in ans.split("|", 1)]
                desc = parts[1] if len(parts) > 1 else ans
                return False, "", desc
            return False, "", ans
    except Exception as e:
        log(f"Aviso na analise visual Hermes: {e}")
    return False, "", ""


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
    p = argparse.ArgumentParser(description="Vigia proativo v2.0 S3CamSentinela -> Hermes Agent")
    p.add_argument("--host", default=os.environ.get("S3CAM_HOST", "192.168.1.100"))
    p.add_argument("--user", default=os.environ.get("S3CAM_USER", "admin"))
    p.add_argument("--password", default=os.environ.get("S3CAM_PASS", "sentinela123"))
    p.add_argument("--targets", default="whatsapp", help="Destinos separados por virgula (ex: whatsapp)")
    p.add_argument("--interval", type=float, default=1.5, help="Intervalo de polling em segundos")
    p.add_argument("--min-score", type=float, default=0.72, help="Confianca minima da IA PicoDet (0.30..0.95)")
    p.add_argument("--confirm", type=int, default=2, help="Leituras consecutivas com pessoa antes de alertar")
    p.add_argument("--cooldown", type=int, default=60, help="Intervalo minimo entre alertas em segundos")
    p.add_argument("--describe", action="store_true", help="Usar visao do Hermes para descrever a cena")
    p.add_argument("--faces-dir", default=None, help=f"Pasta com fotos de pessoas conhecidas (ex: {DEFAULT_FACES_DIR})")
    p.add_argument("--ignore-known", action="store_true", help="Silenciar alerta quando reconhecer pessoa conhecida")
    p.add_argument("--dry-run", action="store_true", help="Simula envio sem disparar mensagem real")
    p.add_argument("--test-once", action="store_true", help="Envia 1 alerta de teste agora e encerra")
    args = p.parse_args()

    global AUTH_HEADER
    if args.user:
        tok = base64.b64encode(f"{args.user}:{args.password}".encode("utf-8")).decode("ascii")
        AUTH_HEADER = f"Basic {tok}"

    base = args.host if args.host.startswith("http") else f"http://{args.host}"
    targets = [t.strip() for t in args.targets.split(",") if t.strip()]
    use_vision = args.describe or bool(args.faces_dir)

    signal.signal(signal.SIGTERM, handle_stop)
    signal.signal(signal.SIGINT, handle_stop)

    if args.test_once:
        st = json.loads(http_get(f"{base}/api/status").decode("utf-8", errors="replace"))
        photo = capture_alert_photo(base)
        now_str = time.strftime("%H:%M:%S")
        msg = (
            f"Teste do Vigia S3-CAM Sentinela v2.0 ({now_str})\n"
            f"IA PicoDet: {st.get('personCount', 0)} pessoa(s) ({int(st.get('bestScore', 0)*100)}%) | "
            f"Armado: {st.get('effectiveArmed', True)} | SD: {st.get('sdStatus', '--')}"
        )
        if use_vision:
            known, name, desc = analyze_with_hermes(photo, args.faces_dir)
            if desc:
                tag = f"CONHECIDO ({name})" if known else "Cena"
                msg += f"\nVisao Hermes [{tag}]: {desc}"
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
        "describe": use_vision,
        "faces_dir": args.faces_dir,
        "ignore_known": args.ignore_known,
        "started_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        "alerts_sent": 0,
        "suppressed_known": 0,
        "last_alert_at": None,
        "last_photo": None,
        "last_error": None,
    }
    save_state(state)
    log(
        f"Vigia v2.0 iniciado (PID={os.getpid()}) | camera={base} | targets={targets} | "
        f"min_score={args.min_score} | cooldown={args.cooldown}s | vision={use_vision}"
    )

    hits = 0
    last_alert_ts = 0.0

    try:
        while running:
            try:
                st = json.loads(http_get(f"{base}/api/status", timeout=5.0).decode("utf-8", errors="replace"))
                state["last_error"] = None

                # Respeita Modo Armado + Agendamento por Horario da ESP32-S3-CAM
                if not st.get("effectiveArmed", True):
                    hits = 0
                    time.sleep(args.interval)
                    continue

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

                    if use_vision:
                        is_known, name, desc = analyze_with_hermes(photo, args.faces_dir)
                        if is_known and args.ignore_known:
                            state["suppressed_known"] += 1
                            state["last_photo"] = photo
                            save_state(state)
                            log(f"Alerta silenciado: pessoa conhecida identificada ({name}) - {desc}")
                            time.sleep(args.interval)
                            continue
                        if desc:
                            prefix = f"Conhecido ({name})" if is_known else "Visao Hermes"
                            msg += f"\n{prefix}: {desc}"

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
