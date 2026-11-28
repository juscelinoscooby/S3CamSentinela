---
name: s3cam-sentinela
description: "Controla e consulta a camera de seguranca ESP32-S3-CAM (S3CamSentinela v2.0) na rede local: captura fotos ao vivo, arma/desarma com agendamento, grava clipes AVI, aciona rele/alarme, consulta logs de alertas, configura Zona ROI, Home Assistant MQTT e alertas inteligentes no WhatsApp/Telegram."
version: 2.0.0
author: Juscelino
license: MIT
platforms: [windows, linux, macos]
metadata:
  hermes:
    tags: [esp32, camera, iot, security, vision, sentinela, microsd, telegram, mqtt, home-assistant]
    category: iot
---

# S3-CAM Sentinela v2.0 (ESP32-S3-CAM com IA Local)

Use esta skill sempre que o usuário pedir para:
- **Ver / olhar a câmera**, tirar uma foto, descrever o que está acontecendo ou verificar se há alguém no ambiente;
- **Armar ou desarmar** a câmera (`arm` / `disarm`) ou configurar **agendamento por horário** (ex.: 22h às 6h);
- **Acionar o relé / buzzer / refletor** conectado a um GPIO livre da ESP32-S3 (`relay on|off|pulse`);
- **Gravar clipe de vídeo AVI** no MicroSD (`rec-avi`) ou listar mídias salvas (`list-sd`);
- Consultar o **log de alertas com data e hora** (`logs`) ou telemetria em tempo real (`status`);
- **Alterar configurações** na NVS (IA PicoDet, movimento, Zona ROI, Home Assistant MQTT, Telegram, MicroSD FIFO, Web OTA);
- Gerenciar o **Vigia Proativo** no WhatsApp com análise visual inteligente do Hermes (diferenciar conhecido vs desconhecido).

## Script CLI da Câmera

Script auxiliar (zero dependências externas):
`%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py`

IP padrão na rede local: `192.168.1.100` (`--host <IP>` ou `S3CAM_HOST`).
Login HTTP Basic Auth padrão: `admin` / `sentinela123` (`--user` / `--password` ou `S3CAM_USER` / `S3CAM_PASS`).
- Dashboard Web: `http://192.168.1.100/`
- Stream MJPEG: `http://192.168.1.100:81/stream`

## Comandos Principais

```powershell
# 1. Capturar foto ao vivo (salva .jpg e imprime PATH + MEDIA:)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" snapshot

# 2. Ver status em tempo real (IA, armado, agenda, ROI, rele, MQTT, SD, Telegram)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" status

# 3. Armar / Desarmar a camera (pausa ou ativa alertas, rele e AVI automatico)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" arm
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" disarm

# 4. Controlar saida fisica (Rele / Buzzer / Refletor)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" relay pulse
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" relay on
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" relay off

# 5. Gravar clipe AVI no MicroSD e consultar logs de alertas
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" rec-avi
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" logs --limit 15

# 6. Rodar IA PicoDet agora / ler ou alterar configuracoes na NVS
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" run-ai
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" config
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" set scheduleEnabled=1 schedStartH=22 schedEndH=6
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" set aviEnabled=1 aviDurationSec=6

# 7. Acoes do MicroSD e Telegram
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" save-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" remount-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" list-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" test-tg

# 8. Vigia Proativo no WhatsApp (respeita Modo Armado + Agenda, opcional visao inteligente / rostos conhecidos)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-start --targets whatsapp --cooldown 60
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-start --targets whatsapp --cooldown 60 --describe
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-start --targets whatsapp --cooldown 60 --describe --faces-dir "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\faces" --ignore-known
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-status
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-stop
```

## Fluxo Recomendado de Uso

1. **Quando o usuário pedir "olha na câmera" / "tem alguém?":**
   - Rode `snapshot` e `status`.
   - Analise o `.jpg` salvo no `PATH` com sua ferramenta de visão e inclua `MEDIA:<caminho>` quando responder no WhatsApp/Telegram.
2. **Quando o usuário pedir "arma a câmera" / "desarma a câmera" / "aciona o alarme" / "grava um vídeo":**
   - Execute diretamente `arm`, `disarm`, `relay pulse` ou `rec-avi` e confirme o resultado.
3. **Reconhecimento de pessoas conhecidas (Vigia Inteligente):**
   - Basta o usuário colocar fotos de referência (ex.: `juscelino.jpg`) em `%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\faces\` e iniciar o vigia com `--describe --faces-dir ...` (e `--ignore-known` se quiser silenciar alertas para conhecidos).
