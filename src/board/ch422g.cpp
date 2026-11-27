#include "ch422g.h"
#include <Wire.h>
#include "board.h"

namespace {
// TP_RST, LCD_BL, LCD_RST high; SD_CS low (Karte dauerhaft ausgewählt), USB_SEL low
uint8_t outState = EXIO_TP_RST | EXIO_LCD_BL | EXIO_LCD_RST;

bool writeRaw(uint8_t addr, uint8_t value) {
    Wire.beginTransmission(addr);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}
}  // namespace

namespace ch422g {
bool begin() {
    bool ok = writeRaw(CH422G_ADDR_MODE, 0x01);  // IO0..7 als Ausgang
    ok &= writeRaw(CH422G_ADDR_OUT, outState);
    return ok;
}

void set(uint8_t mask, bool high) {
    uint8_t next = high ? (outState | mask) : (outState & ~mask);
    if (next == outState) return;
    outState = next;
    writeRaw(CH422G_ADDR_OUT, outState);
}

void setBacklight(bool on) { set(EXIO_LCD_BL, on); }
bool backlight() { return outState & EXIO_LCD_BL; }
}  // namespace ch422g
