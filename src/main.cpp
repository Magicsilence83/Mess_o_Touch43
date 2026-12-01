// Mess-o Touch 4.3 – Heizöl-Füllstandsanzeige
// Waveshare ESP32-S3-Touch-LCD-4.3 + TOF10120
//
// Funktionsumfang wie Mess-o V5 (Messung alle 5 s, Kalibrierung, SD-Protokoll,
// NTP, Webserver, mDNS "oeltank"), Taster und LED werden durch den Touchscreen
// ersetzt: Tippen weckt das Display, im Ruhemodus blinkt es bei niedrigem Füllstand.
#ifndef DISPLAY_TEST  // Env "displaytest" hat ein eigenes setup()/loop()
#include <Arduino.h>
#include <Wire.h>
#include "app/forecast.h"
#include "app/level.h"
#include "app/net.h"
#include "app/ota.h"
#include "app/power.h"
#include "app/settings.h"
#include "app/storage.h"
#include "app/sysinfo.h"
#include "app/web.h"
#include "board/board.h"
#include "board/ch422g.h"
#include "board/display.h"
#include "ui/ui.h"
#include <sdkconfig.h>

// Schutz vor einer veralteten ESP-IDF-Konfiguration: PlatformIO übernimmt Änderungen an
// custom_sdkconfig nicht immer in eine schon vorhandene sdkconfig.<env>. Mit eingeschalteter
// Prüfung stürzt die Firmware beim Wetterabruf ab (siehe platformio.ini).
#if CONFIG_LWIP_CHECK_THREAD_SAFETY
#error "Veraltete sdkconfig: sdkconfig.waveshare_s3_lcd43 und sdkconfig.defaults im Projektordner löschen, neu bauen"
#endif
#if !CONFIG_ESP_PANIC_HANDLER_IRAM
#error "Veraltete sdkconfig: sdkconfig.waveshare_s3_lcd43 und sdkconfig.defaults im Projektordner löschen, neu bauen"
#endif

namespace {
bool hasDisplay = false;
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\nMess-o Touch 4.3, Firmware " FW_VERSION);
    sysinfo::begin();

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
    if (!ch422g::begin()) Serial.println("[IO] CH422G antwortet nicht");

    // Zeitzone sofort setzen: der Verlauf auf der SD-Karte steht in Ortszeit und wird
    // in storage::begin() umgerechnet (NTP kommt erst später mit dem WLAN).
    setenv("TZ", TZ_EU_BERLIN, 1);
    tzset();

    storage::begin();   // vor settings::load(), damit eine V5-config.csv übernommen werden kann
    settings::load();
    level::begin();
    forecast::begin();

    // Ohne Display laufen Messung, SD-Protokoll und Webseite trotzdem weiter.
    hasDisplay = display::begin();
    if (hasDisplay) {
        ui::begin();
        power::begin();
        ota::onStatus([](int pct, const char *text) {
            power::wake();
            ui::showUpdate(pct, text);
        });
    } else {
        Serial.println("[LCD] Display-Start fehlgeschlagen, weiter ohne Anzeige");
    }

    net::begin();   // liest auch die wifi.txt (mit dem OTA-Passwort)
    ota::begin();
    web::begin();
}

void loop() {
    level::loop();
    storage::loop();
    forecast::loop();
    net::loop();
    ota::loop();
    web::loop();
    if (hasDisplay) {
        power::loop();
        ui::loop();
        display::loop();
    }
    delay(5);
}
#endif  // DISPLAY_TEST
