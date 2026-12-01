#pragma once
#include <Arduino.h>

enum class LevelState { Unknown, Ok, Warn, Critical, SensorError };

// Aktueller Messwert (entspricht "Measurement" aus Mess-o V6)
struct Reading {
    bool valid = false;
    uint16_t distance = 0;    // mm, Median aus 5 Einzelmessungen
    float pct = 0;            // 0..100
    float liters = 0;
    uint32_t updatedMs = 0;   // 0 = noch nie gemessen
};

namespace level {
void begin();
void loop();                 // misst alle 5 s (wie V6), eine Einzelmessung pro Aufruf
void measureNow();           // nach neuer Kalibrierung: sofort umrechnen und neu messen (blockiert nicht)
const Reading &current();
bool sensorFound();
bool noEchoNow();            // Sensor antwortet, meldet aber nur "kein Echo" (Grenze in den Einstellungen)
LevelState state();
const char *stateText(LevelState st);
// Kalibrierung über den Touchscreen: aktuellen Abstand als voll/leer übernehmen
bool calibrateFullNow();
bool calibrateEmptyNow();
}
