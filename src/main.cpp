// Mess-o Touch 4.3 – Heizöl-Füllstandsanzeige
// Waveshare ESP32-S3-Touch-LCD-4.3 + TOF10120
//
// Funktionsumfang wie Mess-o V5 (Messung alle 5 s, Kalibrierung, SD-Protokoll,
// NTP, Webserver, mDNS "oeltank"), Taster und LED werden durch den Touchscreen
// ersetzt: Tippen weckt das Display, im Ruhemodus blinkt es bei niedrigem Füllstand.
#include <Arduino.h>
#include <Wire.h>
#include "app/level.h"
#include "app/net.h"
#include "app/power.h"
#include "app/settings.h"
#include "app/storage.h"
#include "app/web.h"
#include "board/board.h"
#include "board/ch422g.h"
#include "board/display.h"
#include "ui/ui.h"

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\nMess-o Touch 4.3, Firmware " FW_VERSION);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
    if (!ch422g::begin()) Serial.println("[IO] CH422G antwortet nicht");

    storage::begin();   // vor settings::load(), damit eine V5-config.csv übernommen werden kann
    settings::load();
    level::begin();

    display::begin();
    ui::begin();
    power::begin();

    net::begin();
    web::begin();
}

void loop() {
    level::loop();
    storage::loop();
    net::loop();
    web::loop();
    power::loop();
    ui::loop();
    display::loop();
    delay(5);
}
