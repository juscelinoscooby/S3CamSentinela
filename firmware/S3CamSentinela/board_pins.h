#pragma once

// ============================================================
// Pinagem da placa ESP32-S3-CAM N16R8 (Freenove / ESP32-S3-EYE)
// Sensor verificado: OV2640 | Flash: 16MB QIO | PSRAM: 8MB OPI
// ============================================================

// Pinos da camera DVP
#define CAM_PIN_PWDN    -1
#define CAM_PIN_RESET   -1
#define CAM_PIN_XCLK    15
#define CAM_PIN_SIOD     4
#define CAM_PIN_SIOC     5

#define CAM_PIN_Y9      16
#define CAM_PIN_Y8      17
#define CAM_PIN_Y7      18
#define CAM_PIN_Y6      12
#define CAM_PIN_Y5      10
#define CAM_PIN_Y4       8
#define CAM_PIN_Y3       9
#define CAM_PIN_Y2      11

#define CAM_PIN_VSYNC    6
#define CAM_PIN_HREF     7
#define CAM_PIN_PCLK    13

// Cartao MicroSD em modo SD_MMC 1-bit (padrao ESP32-S3-CAM / Freenove)
#define SD_MMC_CLK_PIN  39
#define SD_MMC_CMD_PIN  38
#define SD_MMC_D0_PIN   40
