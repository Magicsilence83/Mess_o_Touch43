#pragma once
#include <Arduino.h>

#define FW_VERSION "T1.0"   // "T" = Touch-Variante, unabhängig von der V6-Nummerierung
#define HOSTNAME "oeltank"  // http://oeltank.local (wie V5/V6)

struct Settings {
    // Tankkalibrierung, wie V6 in config.csv: voll,leer,Tankinhalt
    float distFullMm = 400.0f;    // Abstand Sensor -> Öl bei vollem Tank (früher "o_max")
    float distEmptyMm = 1200.0f;  // Abstand Sensor -> Öl bei leerem Tank (früher "o_min")
    float capacityL = 4400.0f;    // Tankinhalt in Litern
    // Anzeige (neu in der Touch-Variante, im NVS gespeichert)
    uint8_t warnPct = 10;         // V6: langsames LED-Blinken unter 10 %
    uint8_t critPct = 5;          // V6: schnelles LED-Blinken unter 5 %
    uint16_t idleTimeoutS = 30;   // V6: Display 30 s an
    bool blinkInIdle = true;
};

namespace settings {
Settings &get();
// Plausibilitätsprüfung wie V6: leer mindestens 50 mm größer als voll, im Sensorbereich
bool tankValid(const Settings &s);
// Laden: config.csv auf der SD-Karte hat Vorrang (wie V6), sonst Kopie aus dem NVS
void load();
// Speichern: NVS + config.csv (überschreiben)
void save();
}
