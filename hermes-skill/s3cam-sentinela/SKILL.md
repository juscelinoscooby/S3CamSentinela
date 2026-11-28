---
name: s3cam-sentinela
description: "Controla e consulta a camera de seguranca ESP32-S3-CAM (S3CamSentinela) na rede local: captura fotos ao vivo para analise visual, consulta deteccao de pessoas (IA PicoDet) e movimento, ajusta configuracoes na NVS, dispara alertas Telegram e gerencia fotos no MicroSD."
version: 1.0.0
author: Juscelino
license: MIT
platforms: [windows, linux, macos]
metadata:
  hermes:
    tags: [esp32, camera, iot, security, vision, sentinela, microsd, telegram]
    category: iot
---

# S3-CAM Sentinela (ESP32-S3-CAM com IA Local)

Use esta skill sempre que o usuário pedir para:
- **Ver / olhar a câmera**, tirar uma foto da câmera, descrever o que está na câmera ou verificar se há alguém no ambiente;
- Consultar o **status da ESP32-S3-CAM** (detecção de pessoas PicoDet, movimento, memória, cartão MicroSD, Telegram);
- **Alterar configurações** da câmera (limiar de confiança da IA, sensibilidade de movimento, timelapse, inverter/espelhar imagem, ativar/desativar alertas);
- Salvar/listar fotos do **MicroSD** ou testar o envio de alertas no **Telegram**.

## Script CLI da Câmera

O script auxiliar (sem dependências externas) está em:
`%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py`

IP padrão da câmera na rede local: `192.168.1.100` (pode ser sobrescrito com `--host <IP>` ou variável `S3CAM_HOST`).
Login HTTP Basic Auth padrão: usuário `admin` / senha `sentinela123` (sobrescrevível com `--user` / `--password` ou `S3CAM_USER` / `S3CAM_PASS`).
- Dashboard Web: `http://192.168.1.100/`
- Stream MJPEG: `http://192.168.1.100:81/stream`

## Comandos Principais

```powershell
# 1. Capturar foto ao vivo (salva em AppData\Local\hermes\images\s3cam_*.jpg e imprime PATH + MEDIA:)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" snapshot

# 2. Ver status em tempo real (pessoas detectadas, confianca %, movimento %, tempo de inferencia, SD, Telegram)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" status

# 3. Rodar inferencia da IA PicoDet imediatamente e mostrar resultado
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" run-ai

# 4. Ler configuracoes atuais salvas na NVS da placa
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" config

# 5. Alterar configuracoes na NVS (ex.: confianca da IA, movimento, timelapse, resolucao 0=QVGA/1=VGA/2=SVGA)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" set aiScoreThr=0.65 timelapseEnabled=1 timelapseIntervalS=60

# 6. Inverter vertical ou espelhar horizontal (0 ou 1)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" flip vflip 1

# 7. Acoes do MicroSD e Telegram
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" save-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" remount-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" list-sd
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" detect-tg
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" test-tg

# 8. Vigia Proativo (envia alertas automaticos com foto via Hermes no WhatsApp/Telegram quando detectar pessoa)
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-start --targets whatsapp --cooldown 60
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-start --targets whatsapp,telegram:SEU_CHAT_ID --cooldown 60
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-status
python "%LOCALAPPDATA%\hermes\skills\s3cam-sentinela\scripts\s3cam.py" watcher-stop
```

## Fluxo Recomendado de Uso

1. **Quando o usuário pedir "olha na câmera" / "o que tem aí?" / "tem alguém?":**
   - Rode `snapshot` (para capturar a imagem atual) e `status` (para ver os dados da IA PicoDet + movimento).
   - Use sua ferramenta de visão para **analisar o arquivo `.jpg` salvo** no `PATH` retornado e descreva objetivamente o que você vê, combinando com a telemetria da placa.
   - Se o usuário estiver no **WhatsApp ou Telegram** (ou pedir a foto), inclua a linha `MEDIA:<caminho_absoluto_do_jpg>` na resposta para enviar a foto anexada.
2. **Quando o usuário pedir ajustes:**
   - Use `set chave=valor` — o script preserva automaticamente as outras configurações da NVS.
   - Chaves principais: `aiEnabled` (`0`/`1`), `aiOnlyOnMotion` (`0`/`1`), `aiScoreThr` (`0.30`–`0.85`), `aiConfirmFrames` (`1`–`5`), `motionEnabled` (`0`/`1`), `motionThreshold` (`10`–`60`), `motionTriggerPct` (`1`–`50`), `alertCooldownSec`, `tgEnabled` (`0`/`1`), `sdSaveEvents` (`0`/`1`), `timelapseEnabled` (`0`/`1`), `timelapseIntervalS`, `frameSize` (`0`=QVGA, `1`=VGA, `2`=SVGA).
3. **Se a câmera não responder no IP padrão:**
   - Avise o usuário para conferir se a ESP32-S3-CAM está ligada no seu Wi-Fi 2.4 GHz ou se mudou de IP (pode passar `--host <novo_ip>`).
