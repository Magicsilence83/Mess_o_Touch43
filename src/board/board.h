// Pinbelegung Waveshare ESP32-S3-Touch-LCD-4.3
// Quelle: Waveshare-Beispiel "esp32-s3-lcd-4.3-a" (ESP-IDF RGB-Panel-Demo).
#pragma once

// ---- I2C (Touch GT911, IO-Expander CH422G, TOF10120 am I2C-Stecker) ----
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 9
#define I2C_FREQ_HZ 100000  // 100 kHz: sicher für TOF10120 an längerem Kabel

// ---- Touch ----
#define PIN_TOUCH_INT 4
#define TOUCH_SWAP_XY 0
#define TOUCH_MIRROR_X 0
#define TOUCH_MIRROR_Y 0

// ---- RGB-Panel ----
#define LCD_H_RES 800
#define LCD_V_RES 480
#define LCD_PCLK_HZ (16 * 1000 * 1000)  // Waveshare-Demo nutzt 30 MHz; 16 MHz ist ohne Bounce-Buffer mit WLAN stabiler
#define PIN_LCD_HSYNC 46
#define PIN_LCD_VSYNC 3
#define PIN_LCD_DE 5
#define PIN_LCD_PCLK 7
// B3..B7, G2..G7, R3..R7
#define PIN_LCD_DATA {14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40}
#define LCD_HSYNC_BP 30
#define LCD_HSYNC_FP 210
#define LCD_HSYNC_PW 30
#define LCD_VSYNC_BP 4
#define LCD_VSYNC_FP 4
#define LCD_VSYNC_PW 4

// ---- SD-Karte (SPI, CS hängt am IO-Expander EXIO4) ----
#define PIN_SD_MOSI 11
#define PIN_SD_MISO 13
#define PIN_SD_CLK 12
#define SD_MOUNT_POINT "/sdcard"

// ---- CH422G IO-Expander ----
#define CH422G_ADDR_MODE 0x24
#define CH422G_ADDR_OUT 0x38
#define EXIO_TP_RST (1 << 1)
#define EXIO_LCD_BL (1 << 2)
#define EXIO_LCD_RST (1 << 3)
#define EXIO_SD_CS (1 << 4)
#define EXIO_USB_SEL (1 << 5)
