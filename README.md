# S3-CAM Sentinela IA

**Câmera de segurança inteligente self-hosted com IA rodando localmente no ESP32-S3-CAM (OV2640), Dashboard Web completo em português, rotação automática no MicroSD, alertas no Telegram e integração nativa com o Hermes Agent (WhatsApp + chat com visão).**

> **Criado por:** Juscelino ([@juscelinoscooby](https://github.com/juscelinoscooby))  
> **Licença:** MIT

---

## Principais Recursos

### No ESP32-S3-CAM (`firmware/S3CamSentinela/`)
- **IA Local de Detecção de Pessoas (ESP-DL PicoDet INT8):** roda direto no microcontrolador com aceleração em hardware **ESP32-S3 PIE SIMD** (~180–220 ms por frame, sem depender de nuvem) e envia coordenadas das caixas de detecção + confiança %.
- **Pipeline em 2 Estágios:**
  1. **Detecção de movimento adaptativa** em grade `16×12` com modelo de fundo EMA e rejeição de mudança brusca de luz.
  2. **Detecção de pessoas PicoDet INT8** + confirmação temporal (exige frames consecutivos para cortar falsos positivos).
- **Dashboard Web Moderno em Português (4 Menus + 5 Sub-menus):**
  - **Ao Vivo:** stream MJPEG (`:81/stream`) com overlay `<canvas>` desenhando caixas verdes da IA em tempo real, barra de uso do MicroSD, relógio NTP local e telemetria.
  - **Gerenciar Imagens (MicroSD):** galeria visual com miniaturas (*thumbnails*), filtros (*Todas / Eventos / Timelapse*), visualizador **Lightbox** em tela cheia, download e exclusão individual ou por pasta.
  - **Log de Alertas:** histórico com **data e hora (NTP)**, filtros por categoria (`PESSOA`, `TELEGRAM`, `SD`, `SISTEMA`), link direto para a foto do evento e persistência em `/eventos/alertas.log` no MicroSD.
  - **Configurações (NVS):** organizadas em 5 sub-menus (*IA & Movimento*, *Telegram*, *MicroSD & Timelapse*, *Rede & Relógio*, *Login & Segurança*).
- **Login e Proteção de Acesso:** autenticação **HTTP Basic Auth** na porta 80 + chave aleatória por boot (`streamKey`) protegendo o stream MJPEG na porta 81.
- **Gerenciamento Automático do Cartão MicroSD (FIFO):** apaga automaticamente as fotos mais antigas quando atinge o limite de fotos por pasta ou o espaço mínimo livre configurado — o cartão nunca enche.
- **Alertas com Foto no Telegram:** envio direto via HTTPS sem bibliotecas externas + botão **Detectar Chat ID** automático via `getUpdates`.
- **Fallback Access Point:** caso o Wi-Fi não conecte no boot, abre a rede `S3CAM-SENTINELA` (senha `12345678`) em `http://192.168.4.1/` para configuração pela web.
- **Partição Customizada 16 MB (`partitions.csv`):** dois slots de **6,5 MB** prontos para OTA + NVS + SPIFFS.

### Integração com Hermes Agent (`hermes-skill/s3cam-sentinela/`)
- **Skill `s3cam-sentinela` + CLI (`s3cam.py`):** permite conversar com o Hermes Agent (Desktop, WhatsApp ou Telegram) para tirar fotos, descrever a cena com visão, consultar status da IA, listar fotos do MicroSD e alterar configurações na NVS.
- **Vigia Proativo (`s3cam_watcher.py`):** serviço leve em segundo plano no PC que monitora `/api/status` e envia alertas automáticos com foto via `hermes send` no **WhatsApp** (com suporte opcional a descrição visual da cena pelo Hermes `--describe`).

---

## Arquitetura

```mermaid
flowchart LR
  CAM["ESP32-S3-CAM N16R8\nOV2640 + 8MB PSRAM"] --> MOT["Estagio 1\nMovimento EMA 16x12"]
  MOT --> AI["Estagio 2\nESP-DL PicoDet INT8 (PIE SIMD)"]
  AI --> SD["MicroSD (SD_MMC 1-bit)\n/eventos + /timelapse + alertas.log\nRotacao FIFO"]
  AI --> TG["Telegram Bot API\nFoto + Legenda (HTTPS)"]
  CAM --> WEB["Dashboard Web (:80) + MJPEG (:81)\nBasic Auth + streamKey"]
  WEB <--> HERMES["Hermes Agent\nSkill s3cam.py + Vigia Proativo"]
  HERMES --> WA["WhatsApp / Chat com Visao"]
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
4. Configure o menu **Ferramentas (Tools)** exatamente assim:
   - **Placa:** `ESP32S3 Dev Module`
   - **Flash Size:** `16MB (128Mb)`
   - **Flash Mode:** `QIO 80MHz`
   - **PSRAM:** `OPI PSRAM`
   - **Partition Scheme:** **`Custom`** *(usa o arquivo `partitions.csv` incluído no projeto)*
   - **USB CDC On Boot:** `Disabled` *(para placas com chip CH340/UART0; use `Enabled` se usar apenas USB OTG nativo)*
   - **Upload Speed:** `921600`
5. Clique em **Upload (→)** e acompanhe o **Monitor Serial (`115200 baud`)**.

### Primeiro Acesso
1. Se ainda não tiver configurado seu Wi-Fi, conecte-se na rede **`S3CAM-SENTINELA`** (senha **`12345678`**) e abra `http://192.168.4.1/`.
2. **Login padrão da Interface Web:**
   - **Usuário:** `admin`
   - **Senha:** `sentinela123`
3. Vá em **Configurações (NVS) → 4. Rede & Relógio**, salve seu Wi-Fi **2.4 GHz** e fuso horário, e clique em **Reiniciar Placa**.
4. Troque a senha padrão em **Configurações (NVS) → 5. Login & Segurança**.
5. Para ativar o **Telegram**: cole seu Bot Token do `@BotFather`, envie `/start` para o seu bot no Telegram, clique em **Detectar Chat ID**, marque **Ativar Alertas** e clique em **Salvar Configurações**.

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
   # Status em tempo real
   python scripts/s3cam.py status

   # Capturar foto
   python scripts/s3cam.py snapshot

   # Iniciar vigia proativo enviando fotos no WhatsApp via Hermes
   python scripts/s3cam.py watcher-start --targets whatsapp --cooldown 60 --min-score 0.72

   # Verificar ou parar o vigia
   python scripts/s3cam.py watcher-status
   python scripts/s3cam.py watcher-stop
   ```

---

## Notas de Segurança

- Este projeto foi feito para uso em **rede local (LAN / VLAN IoT)**. Não exponha as portas `80` e `81` diretamente na internet — use VPN (ex.: WireGuard/Tailscale) ou proxy reverso com HTTPS se precisar de acesso externo.
- Altere o login padrão (`admin` / `sentinela123`) no primeiro uso.
- Nenhuma credencial pessoal fica gravada no código-fonte: Wi-Fi, senha web e Token do Telegram são salvos apenas na memória **NVS** do dispositivo.

---

## Estrutura do Repositório

```text
S3CamSentinela/
├── firmware/
│   └── S3CamSentinela/
│       ├── S3CamSentinela.ino              # Fluxo principal, HTTP/MJPEG, FreeRTOS visionTask
│       ├── app_config.h                    # Configuracoes persistentes na NVS (Preferences)
│       ├── board_pins.h                    # Pinagem ESP32-S3-CAM N16R8 (OV2640 + SD_MMC)
│       ├── vision_ai.h                     # Movimento EMA 16x12 + IA ESP-DL PicoDet INT8
│       ├── sd_storage.h                    # Gerenciador MicroSD + rotacao automatica FIFO
│       ├── alert_log.h                     # Log de alertas com data/hora (RAM + MicroSD)
│       ├── telegram_client.h               # Envio de fotos HTTPS + auto-deteccao Chat ID
│       ├── web_ui.h                        # Interface Web completa (4 menus + Lightbox)
│       ├── dl_resize_compat.cpp            # Compatibilidade Resize + despachante Conv S8 PIE
│       ├── dl_tie728_s8_*.S / .inc         # Kernels oficiais Espressif TIE728 PIE SIMD (Apache 2.0)
│       ├── pedestrian_model_data.h         # Modelo Espressif PicoDet INT8 em RODATA (Apache 2.0)
│       └── partitions.csv                  # Tabela de particoes 16 MB (6.5 MB x 2 OTA)
├── hermes-skill/
│   └── s3cam-sentinela/
│       ├── SKILL.md                        # Skill para o Hermes Agent
│       └── scripts/
│           ├── s3cam.py                    # CLI cliente HTTP/Basic Auth + controle do vigia
│           └── s3cam_watcher.py            # Vigia proativo em segundo plano (WhatsApp/Telegram)
├── LICENSE
└── README.md
```

---

## Créditos e Referências

- **Criador:** Juscelino ([@juscelinoscooby](https://github.com/juscelinoscooby))
- **IA embarcada:** [Espressif ESP-DL](https://github.com/espressif/esp-dl) (`pedestrian_detect_pico_s8_v1` e kernels TIE728 PIE SIMD — licença Apache 2.0)
- **Inspiração arquitetural:** [PeterkoCZ91/DFR1154-ai-camera](https://github.com/PeterkoCZ91/DFR1154-ai-camera) (licença MIT)
