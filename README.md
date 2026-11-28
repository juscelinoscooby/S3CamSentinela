# S3-CAM Sentinela IA v2.0

**Câmera de segurança inteligente self-hosted com IA rodando localmente no ESP32-S3-CAM (OV2640), Dashboard Web completo em português, Web OTA, Zona de Detecção (ROI), Modo Armado com Agendamento, Home Assistant (MQTT Auto-Discovery), Relé/Buzzer, Clipes AVI no MicroSD, Telegram e integração inteligente com o Hermes Agent (WhatsApp + Visão + Reconhecimento de Conhecidos).**

> **Criado por:** Juscelino ([@juscelinoscooby](https://github.com/juscelinoscooby))  
> **Licença:** MIT  
> **Zero bibliotecas externas na Arduino IDE** (compila direto com o core `esp32` da Espressif!)

---

## Principais Recursos (v2.0)

### No ESP32-S3-CAM (`firmware/S3CamSentinela/`)
- **IA Local de Detecção de Pessoas (ESP-DL PicoDet INT8):** roda direto no microcontrolador com aceleração em hardware **ESP32-S3 PIE SIMD** (~180–220 ms por frame, sem nuvem) e desenha caixas verdes + confiança % ao vivo.
- **Zona de Detecção Desenhável (ROI):** clique e arraste no vídeo ao vivo para definir a área monitorada (ex.: porta ou portão) — tanto o movimento 16×12 quanto a IA PicoDet ignoram falsos positivos fora da zona.
- **Modo Armado / Desarmado + Agendamento por Horário:** arme ou desarme com 1 clique no topo do Dashboard, pelo Home Assistant ou mandando no WhatsApp para o Hermes; suporta janela automática (ex.: `22h` às `06h`, inclusive cruzando a meia-noite).
- **Atualização via Wi-Fi (Web OTA pelo Navegador):** envia o novo `.bin` direto em *Configurações → 5. Login & Web OTA* usando os dois slots de **6,5 MB** no `partitions.csv` — nunca mais precisa tirar a câmera do lugar ou plugar USB.
- **Integração Nativa com Home Assistant (MQTT Auto-Discovery):** cliente MQTT 3.1.1 próprio sem bibliotecas externas (`mqtt_ha.h`), criando automaticamente os sensores **Pessoa Detectada**, **Movimento**, **Confiança IA (%)**, **MicroSD Livre (MB)** e os interruptores bidirecionais **Modo Armado** e **Saída Relé/Alarme**.
- **Acionamento de Hardware (Relé / Buzzer / Refletor / LED):** dispara automaticamente por `N` segundos um GPIO livre seguro (`GPIO 1, 2, 41, 42, 47, 48`, ativo-HIGH ou ativo-LOW) ao confirmar pessoa em modo armado, além de controle manual via web/MQTT/Hermes.
- **Gravação de Fotos JPG + Clipes Curtos AVI (MJPEG) no MicroSD:** grava foto e/ou clipe AVI padrão RIFF (3–15 s, ~7 FPS, compatível com VLC e Windows) em `/eventos/` com **rotação automática FIFO** para o cartão nunca encher.
- **Dashboard Web Moderno em Português (4 Menus + 5 Sub-menus NVS):**
  - **Ao Vivo:** stream MJPEG (`:81/stream`), overlay `<canvas>` (ROI + caixas IA), botão Armado/Desarmado, Gravar AVI, Relé, barra do MicroSD e telemetria.
  - **Mídia (Fotos / AVI):** galeria visual com miniaturas, filtros (*Todas / Eventos / Clipes AVI / Timelapse*), Lightbox para fotos, download e exclusão.
  - **Log de Alertas:** histórico com **data e hora (NTP)** persistido em `/eventos/alertas.log` com filtros (`PESSOA`, `TELEGRAM`, `AVI`, `RELE`, `MQTT`, `SD`, `SISTEMA`).
  - **Configurações (NVS):** 5 sub-menus (*IA/Agenda/ROI*, *Telegram & Home Assistant*, *MicroSD/Timelapse/AVI*, *Hardware & Rede*, *Login & Web OTA*).
- **Login e Proteção de Acesso:** autenticação **HTTP Basic Auth** na porta 80 + chave aleatória por boot (`streamKey`) na porta 81.
- **Alertas com Foto no Telegram:** envio direto via HTTPS + botão **Detectar Chat ID** automático via `getUpdates`.
- **Fallback Access Point:** caso o Wi-Fi não conecte no boot, abre a rede `S3CAM-SENTINELA` (senha `12345678`) em `http://192.168.4.1/`.

### Integração Inteligente com Hermes Agent (`hermes-skill/s3cam-sentinela/`)
- **Skill `s3cam-sentinela` + CLI (`s3cam.py`):** controle completo por chat (Desktop, WhatsApp ou Telegram): `snapshot`, `status`, `arm`, `disarm`, `relay [on|off|pulse]`, `rec-avi`, `logs`, `list-sd` e `set`.
- **Vigia Proativo Inteligente (`s3cam_watcher.py`):**
  - Respeita automaticamente o **Modo Armado + Agendamento** da câmera.
  - **`--describe`:** usa a visão do Hermes para descrever a cena no WhatsApp (ex.: *"Pessoa com mochila parada na porta"*).
  - **`--faces-dir` + `--ignore-known`:** compara com fotos de referência de pessoas conhecidas (ex.: `faces/juscelino.jpg`) para identificar **Conhecido vs Desconhecido** e opcionalmente silenciar alertas quando reconhecer você.

---

## Arquitetura

```mermaid
flowchart LR
  CAM["ESP32-S3-CAM N16R8\nOV2640 + 8MB PSRAM"] --> MOT["Estagio 1\nMovimento EMA 16x12 + ROI"]
  MOT --> AI["Estagio 2\nESP-DL PicoDet INT8 (PIE SIMD)"]
  AI --> ARM{"Armado + Agenda?"}
  ARM --> SD["MicroSD (SD_MMC 1-bit)\nJPG + Clipes AVI + alertas.log\nRotacao FIFO"]
  ARM --> REL["Hardware GPIO\nRele / Buzzer / Refletor"]
  ARM --> TG["Telegram Bot API\nFoto + Legenda (HTTPS)"]
  CAM <--> HA["Home Assistant\nMQTT Auto-Discovery"]
  CAM --> WEB["Dashboard Web (:80) + Web OTA\nMJPEG (:81) + Basic Auth"]
  WEB <--> HERMES["Hermes Agent\nSkill s3cam.py + Vigia Inteligente"]
  HERMES --> WA["WhatsApp\nVisao + Conhecido vs Desconhecido"]
```

---

## Hardware Compatível e Pinagem

Projetado e validado na placa **ESP32-S3-CAM N16R8** (pinagem padrão *Freenove ESP32-S3-WROOM / ESP32-S3-EYE*):

| Componente | Especificação |
|---|---|
| **MCU** | ESP32-S3 Dual-Core 240 MHz (com instruções PIE SIMD) |
| **Flash** | 16 MB QIO |
| **PSRAM** | 8 MB Octal PSRAM (OPI) |
| **Sensor de Câmera** | OV2640 (2 MP) |
| **Cartão MicroSD** | FAT32 (MBR), modo `SD_MMC` 1-bit (`CLK=39`, `CMD=38`, `D0=40`) |
| **GPIOs Livres (Relé / Buzzer / LED)** | `GPIO 1`, `GPIO 2` *(padrão)*, `GPIO 41`, `GPIO 42`, `GPIO 47`, `GPIO 48` |

<details>
<summary><strong>Pinagem completa da câmera (board_pins.h)</strong></summary>

| Sinal | GPIO | Sinal | GPIO |
|---|---:|---|---:|
| `XCLK` | 15 | `Y9` | 16 |
| `SIOD (SDA)` | 4 | `Y8` | 17 |
| `SIOC (SCL)` | 5 | `Y7` | 18 |
| `VSYNC` | 6 | `Y6` | 12 |
| `HREF` | 7 | `Y5` | 10 |
| `PCLK` | 13 | `Y4` | 8 |
| `Y2` | 11 | `Y3` | 9 |
| `SD_CLK` | 39 | `SD_CMD` | 38 |
| `SD_D0` | 40 | `PWDN / RESET` | -1 |

</details>

---

## Como Compilar e Gravar na Arduino IDE

1. Instale a **Arduino IDE 2.x** e adicione a URL da Espressif em **Arquivo → Preferências → URLs Adicionais**:
   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. No **Gerenciador de Placas**, instale o pacote **`esp32` by Espressif Systems** (versão `4.0.0` ou compatível com `esp-dl`).
3. Copie a pasta `firmware/S3CamSentinela` para o seu Sketchbook (`Documentos\Arduino\S3CamSentinela`) e abra `S3CamSentinela.ino`.
4. Configure o menu **Ferramentas (Tools)**:
   - **Placa:** `ESP32S3 Dev Module`
   - **Flash Size:** `16MB (128Mb)`
   - **Flash Mode:** `QIO 80MHz`
   - **PSRAM:** `OPI PSRAM`
   - **Partition Scheme:** **`Custom`** *(usa o arquivo `partitions.csv` com 2 slots OTA de 6,5 MB)*
   - **USB CDC On Boot:** `Disabled` *(para placas com chip CH340/UART0; use `Enabled` se usar apenas USB OTG nativo)*
   - **Upload Speed:** `921600`
5. Clique em **Upload (→)** para a primeira gravação. Nas atualizações futuras, basta usar **Sketch → Exportar Binário Compilado** e enviar o `.bin` pelo navegador em **Configurações → 5. Login & Web OTA**!

### Primeiro Acesso
1. Se ainda não tiver configurado seu Wi-Fi, conecte-se na rede **`S3CAM-SENTINELA`** (senha **`12345678`**) e abra `http://192.168.4.1/`.
2. **Login padrão da Interface Web:**
   - **Usuário:** `admin`
   - **Senha:** `sentinela123`
3. Vá em **Configurações (NVS) → 4. Hardware & Rede**, salve seu Wi-Fi **2.4 GHz** e fuso horário, e clique em **Reiniciar Placa**.
4. Troque a senha padrão em **Configurações (NVS) → 5. Login & Web OTA**.

---

## Integração com o Hermes Agent (Opcional)

1. Copie a pasta `hermes-skill/s3cam-sentinela` para o diretório de skills do Hermes Agent (no Windows: `%LOCALAPPDATA%\hermes\skills\s3cam-sentinela`).
2. Defina as variáveis de ambiente (ou passe `--host`, `--user`, `--password`):
   ```powershell
   $env:S3CAM_HOST = "192.168.1.100"
   $env:S3CAM_USER = "admin"
   $env:S3CAM_PASS = "sua_senha"
   ```
3. Exemplos de uso via CLI:
   ```powershell
   # Status em tempo real, snapshot e log de alertas
   python scripts/s3cam.py status
   python scripts/s3cam.py snapshot
   python scripts/s3cam.py logs --limit 15

   # Armar / desarmar, acionar rele/alarme e gravar clipe AVI
   python scripts/s3cam.py arm
   python scripts/s3cam.py disarm
   python scripts/s3cam.py relay pulse
   python scripts/s3cam.py rec-avi

   # Vigia proativo no WhatsApp com visao inteligente e filtro de pessoas conhecidas
   python scripts/s3cam.py watcher-start --targets whatsapp --cooldown 60 --describe --faces-dir "./faces" --ignore-known
   python scripts/s3cam.py watcher-status
   python scripts/s3cam.py watcher-stop
   ```

---

## Notas de Segurança

- Este projeto foi feito para uso em **rede local (LAN / VLAN IoT)**. Não exponha as portas `80` e `81` diretamente na internet — use VPN (ex.: WireGuard/Tailscale) ou proxy reverso com HTTPS se precisar de acesso externo.
- Altere o login padrão (`admin` / `sentinela123`) no primeiro uso.
- Nenhuma credencial pessoal fica gravada no código-fonte: Wi-Fi, senha web, Token do Telegram e credenciais MQTT são salvos apenas na memória **NVS** do dispositivo.

---

## Estrutura do Repositório

```text
S3CamSentinela/
├── firmware/
│   └── S3CamSentinela/
│       ├── S3CamSentinela.ino              # Fluxo principal, HTTP/MJPEG/OTA, MQTT, FreeRTOS
│       ├── app_config.h                    # Configuracoes V2.0 persistentes na NVS
│       ├── board_pins.h                    # Pinagem ESP32-S3-CAM N16R8 (OV2640 + SD_MMC)
│       ├── vision_ai.h                     # Movimento EMA 16x12 + IA PicoDet + filtro ROI
│       ├── sd_storage.h                    # Gerenciador MicroSD (JPG + AVI) + FIFO
│       ├── avi_recorder.h                  # Gravador RIFF/AVI (MJPEG) padrao VLC/Windows
│       ├── mqtt_ha.h                       # Cliente MQTT 3.1.1 + Home Assistant Discovery
│       ├── alert_log.h                     # Log de alertas com data/hora (RAM + MicroSD)
│       ├── telegram_client.h               # Envio de fotos HTTPS + auto-deteccao Chat ID
│       ├── web_ui.h                        # Dashboard Web V2.0 (ROI, OTA, AVI, Rele, MQTT)
│       ├── dl_resize_compat.cpp            # Compatibilidade Resize + despachante Conv S8 PIE
│       ├── dl_tie728_s8_*.S / .inc         # Kernels oficiais Espressif TIE728 PIE SIMD (Apache 2.0)
│       ├── pedestrian_model_data.h         # Modelo Espressif PicoDet INT8 em RODATA (Apache 2.0)
│       └── partitions.csv                  # Tabela de particoes 16 MB (6.5 MB x 2 OTA)
├── hermes-skill/
│   └── s3cam-sentinela/
│       ├── SKILL.md                        # Skill v2.0 para o Hermes Agent
│       └── scripts/
│           ├── s3cam.py                    # CLI cliente HTTP/Basic Auth + controle completo
│           └── s3cam_watcher.py            # Vigia proativo com Visao Hermes (Conhecido vs Desconhecido)
├── LICENSE
└── README.md
```

---

## Créditos e Referências

- **Criador:** Juscelino ([@juscelinoscooby](https://github.com/juscelinoscooby))
- **IA embarcada:** [Espressif ESP-DL](https://github.com/espressif/esp-dl) (`pedestrian_detect_pico_s8_v1` e kernels TIE728 PIE SIMD — licença Apache 2.0)
- **Inspiração arquitetural:** [PeterkoCZ91/DFR1154-ai-camera](https://github.com/PeterkoCZ91/DFR1154-ai-camera) (licença MIT)
