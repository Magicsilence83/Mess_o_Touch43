#include "touch_gt911.h"
#include <Wire.h>
#include "board.h"
#include "ch422g.h"

namespace {
uint8_t addr = 0;
uint16_t maxX = LCD_H_RES, maxY = LCD_V_RES;
bool lastPressed = false;
uint8_t errors = 0;  // aufeinanderfolgende Lesefehler
uint16_t lastX = 0, lastY = 0;

bool writeReg(uint16_t reg, const uint8_t *data, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    for (size_t i = 0; i < len; i++) Wire.write(data[i]);
    return Wire.endTransmission() == 0;
}

bool readReg(uint16_t reg, uint8_t *data, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(addr, (uint8_t)len) != len) return false;
    for (size_t i = 0; i < len; i++) data[i] = Wire.read();
    return true;
}

bool probe(uint8_t a) {
    Wire.beginTransmission(a);
    return Wire.endTransmission() == 0;
}
}  // namespace

namespace gt911 {
bool begin() {
    // Reset-Sequenz: INT während Reset low => I2C-Adresse 0x5D
    pinMode(PIN_TOUCH_INT, OUTPUT);
    digitalWrite(PIN_TOUCH_INT, LOW);
    ch422g::set(EXIO_TP_RST, false);
    delay(20);
    ch422g::set(EXIO_TP_RST, true);
    delay(60);
    pinMode(PIN_TOUCH_INT, INPUT);
    delay(50);

    if (probe(0x5D)) addr = 0x5D;
    else if (probe(0x14)) addr = 0x14;
    else return false;

    uint8_t cfg[4];
    if (readReg(0x8048, cfg, 4)) {  // X/Y-Auflösung aus der Touch-Konfiguration
        uint16_t x = cfg[0] | (cfg[1] << 8);
        uint16_t y = cfg[2] | (cfg[3] << 8);
        if (x > 0 && y > 0) { maxX = x; maxY = y; }
    }
    return true;
}

uint8_t address() { return addr; }

bool read(uint16_t &x, uint16_t &y) {
    if (!addr) return false;
    uint8_t status = 0;
    // Lesefehler (z. B. Störung auf dem mit dem TOF10120 geteilten Bus) oder noch keine
    // neuen Daten: letzten Zustand halten, sonst bricht eine Wischgeste ab und springt nach (0,0)
    // Nach mehreren Fehlern in Folge (~100 ms) gilt der Finger als losgelassen, damit ein
    // dauerhaft gestörter Bus keine endlose Berührung erzeugt.
    bool ok = readReg(0x814E, &status, 1);
    errors = ok ? 0 : min<uint8_t>(errors + 1, 255);
    if (errors > 5) lastPressed = false;
    if (!ok || !(status & 0x80)) {
        x = lastX; y = lastY;
        return lastPressed;
    }
    uint8_t points = status & 0x0F;
    bool pressed = false;
    if (points > 0 && points <= 5) {
        uint8_t p[8];
        if (readReg(0x814F, p, 8)) {
            uint32_t rx = p[1] | (p[2] << 8);
            uint32_t ry = p[3] | (p[4] << 8);
#if TOUCH_SWAP_XY
            uint32_t t = rx; rx = ry; ry = t;
#endif
            // auf Panelauflösung skalieren, falls der GT911 anders konfiguriert ist
            if (maxX != LCD_H_RES) rx = rx * LCD_H_RES / maxX;
            if (maxY != LCD_V_RES) ry = ry * LCD_V_RES / maxY;
#if TOUCH_MIRROR_X
            rx = LCD_H_RES - 1 - rx;
#endif
#if TOUCH_MIRROR_Y
            ry = LCD_V_RES - 1 - ry;
#endif
            x = min<uint32_t>(rx, LCD_H_RES - 1);
            y = min<uint32_t>(ry, LCD_V_RES - 1);
            pressed = true;
        } else {
            x = lastX; y = lastY;
            pressed = lastPressed;  // Lesefehler: Zustand halten
        }
    }
    uint8_t zero = 0;
    writeReg(0x814E, &zero, 1);
    lastPressed = pressed;
    if (pressed) { lastX = x; lastY = y; }
    else { x = lastX; y = lastY; }
    return pressed;
}
}  // namespace gt911
