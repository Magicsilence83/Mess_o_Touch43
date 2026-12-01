#pragma once
#include <Arduino.h>

// Ruhemodus ersetzt Taster und LED aus V5:
//  - Tippen auf das Display weckt es (der erste Tipp löst nichts aus).
//  - Nach der eingestellten Zeit ohne Berührung geht die Beleuchtung aus.
//  - Ist der Füllstand niedrig, blinkt das Display im Ruhemodus statt der LED:
//    langsam unter der Warnschwelle, schnell unter der kritischen Schwelle,
//    Doppelblitz bei Sensorfehler.
namespace power {
enum class Mode { Active, Idle };

void begin();
void loop();
bool filterTouch(bool pressed);   // aus dem Touch-Treiber, true = an LVGL weitergeben
Mode mode();
void wake();
void sleepNow();
void blinkTest(uint32_t ms);      // Vorschau des Blinkens aus den Einstellungen
}
