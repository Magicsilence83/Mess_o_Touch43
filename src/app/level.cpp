#include "level.h"
#include "settings.h"
#include "../sensor/TOF10120.h"

namespace {
constexpr uint32_t MEASURE_INTERVAL_MS = 5000;
Reading r;
uint32_t lastMeasure = 0;
bool found = false;
bool everMeasured = false;
}  // namespace

namespace level {
void begin() {
    found = initTOF10120();
    measureNow();
}

void measureNow() {
    lastMeasure = millis();
    everMeasured = true;
    uint16_t d;
    if (!readTOF10120Median(d)) {
        if (r.valid) Serial.println("[TOF] Sensorfehler: kein gültiger Messwert");
        r.valid = false;
        return;
    }
    // Umrechnung wie V6 (linear): Prozent = (leer - Messwert) / (leer - voll) * 100
    const Settings &s = settings::get();
    float pct = (s.distEmptyMm - d) / (s.distEmptyMm - s.distFullMm) * 100.0f;
    r.pct = constrain(pct, 0.0f, 100.0f);
    r.distance = d;
    r.liters = s.capacityL * r.pct / 100.0f;
    r.valid = true;
    r.updatedMs = millis();
}

void loop() {
    if (millis() - lastMeasure >= MEASURE_INTERVAL_MS) measureNow();
}

const Reading &current() { return r; }
bool sensorFound() { return found; }

LevelState state() {
    if (!r.valid) return everMeasured ? LevelState::SensorError : LevelState::Unknown;
    const Settings &s = settings::get();
    if (r.pct < s.critPct) return LevelState::Critical;
    if (r.pct < s.warnPct) return LevelState::Warn;
    return LevelState::Ok;
}

const char *stateText(LevelState st) {
    switch (st) {
        case LevelState::Ok: return "Füllstand OK";
        case LevelState::Warn: return "Füllstand niedrig";
        case LevelState::Critical: return "Bitte nachfüllen!";
        case LevelState::SensorError: return "Sensorfehler";
        default: return "Warte auf Messung…";
    }
}

bool calibrateFullNow() {
    if (!r.valid) return false;
    Settings c = settings::get();
    c.distFullMm = r.distance;
    if (!settings::tankValid(c)) return false;
    settings::get() = c;
    settings::save();
    measureNow();
    return true;
}

bool calibrateEmptyNow() {
    if (!r.valid) return false;
    Settings c = settings::get();
    c.distEmptyMm = r.distance;
    if (!settings::tankValid(c)) return false;
    settings::get() = c;
    settings::save();
    measureNow();
    return true;
}
}  // namespace level
