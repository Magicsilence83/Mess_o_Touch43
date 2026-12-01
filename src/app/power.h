#pragma once
#include <Arduino.h>

// Ruhemodus ersetzt Taster und LED aus V5:
//  - Tippen auf das Display weckt es (der erste Tipp löst nichts aus).
//  - Nach der eingestellten Zeit ohne Berührung wird der Bildschirm schwarz (die Beleuchtung
//    bleibt an, siehe power.cpp).
//  - Bei Warnung, kritischem Stand oder Sensorfehler zeigt der Ruhemodus statt Schwarz
//    dauerhaft eine rote Meldung mit Restprozent und geschätzten Tagen (kein Blinken).
namespace power {
enum class Mode { Active, Idle };

void begin();
void loop();
bool filterTouch(bool pressed);   // aus dem Touch-Treiber, true = an LVGL weitergeben
Mode mode();
void wake();
void sleepNow();
void warningPreview(uint32_t ms); // Vorschau der Warnanzeige aus den Einstellungen
}
