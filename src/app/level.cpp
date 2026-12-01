#include "level.h"
#include "settings.h"
#include "../sensor/TOF10120.h"

// Messung wie V6: Median aus 5 Einzelmessungen im Abstand von 20 ms, alle 5 s.
// Anders als V6 werden die Einzelmessungen nicht am Stück (mit delay) gelesen, sondern
// eine pro Durchlauf von loop(). So bleibt die Oberfläche während der Messung flüssig.
namespace {
constexpr uint32_t MEASURE_INTERVAL_MS = 5000;
constexpr uint32_t SAMPLE_GAP_MS = 20;
constexpr uint8_t SAMPLES = 5;
constexpr uint32_t SENSOR_PROBE_MS = 30000;

Reading r;
uint32_t lastMeasure = 0;
bool found = false;
bool everMeasured = false;

// laufender Messzyklus
bool running = false;
uint8_t taken = 0, good = 0;
uint16_t samples[SAMPLES];
uint32_t nextSample = 0;

void startCycle() {
    running = true;
    taken = good = 0;
    nextSample = lastMeasure = millis();
}

// Umrechnung wie V6 (linear): Prozent = (leer - Messwert) / (leer - voll) * 100
void applyDistance(uint16_t d) {
    const Settings &s = settings::get();
    float pct = (s.distEmptyMm - d) / (s.distEmptyMm - s.distFullMm) * 100.0f;
    r.pct = constrain(pct, 0.0f, 100.0f);
    r.distance = d;
    r.liters = s.capacityL * r.pct / 100.0f;
    r.valid = true;
    r.updatedMs = millis();
}

void finishCycle() {
    running = false;
    everMeasured = true;
    if (good == 0 || good * 2 < SAMPLES) {  // weniger als die Hälfte gültig
        if (r.valid) Serial.println("[TOF] Sensorfehler: kein gültiger Messwert");
        r.valid = false;
        if (good == 0) found = false;  // antwortet gar nicht mehr: nur noch alle 30 s nachsehen
        return;
    }
    // Insertion-Sort, dann Median
    for (uint8_t i = 1; i < good; i++) {
        uint16_t key = samples[i];
        int8_t j = i - 1;
        while (j >= 0 && samples[j] > key) {
            samples[j + 1] = samples[j];
            j--;
        }
        samples[j + 1] = key;
    }
    applyDistance(samples[good / 2]);
}
}  // namespace

namespace level {
void begin() {
    found = initTOF10120();
    startCycle();
}

void measureNow() {
    // Neue Kalibrierung sofort auf den letzten Messwert anwenden, dann frisch messen.
    if (r.valid) applyDistance(r.distance);
    if (!running) startCycle();
}

void loop() {
    uint32_t now = millis();
    // Kein Sensor am Bus: nur alle 30 s nachsehen, ob er inzwischen angeschlossen ist,
    // statt alle 5 s fünf Leseversuche (jeder erzeugt eine I2C-Fehlermeldung im Log).
    if (!found) {
        static uint32_t lastProbe = 0;
        everMeasured = true;  // Zustand "Sensorfehler"
        r.valid = false;
        if (now - lastProbe < SENSOR_PROBE_MS) return;
        lastProbe = now;
        found = initTOF10120();
        if (found) startCycle();
        return;
    }
    if (!running) {
        if (now - lastMeasure >= MEASURE_INTERVAL_MS) startCycle();
        return;
    }
    if ((int32_t)(now - nextSample) < 0) return;
    uint16_t v;
    if (readTOF10120(v)) samples[good++] = v;
    taken++;
    nextSample = now + SAMPLE_GAP_MS;
    if (taken >= SAMPLES) finishCycle();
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

namespace {
bool calibrate(bool full) {
    if (!r.valid) return false;
    Settings c = settings::get();
    (full ? c.distFullMm : c.distEmptyMm) = r.distance;
    if (!settings::tankValid(c)) return false;
    settings::get() = c;
    settings::save();
    measureNow();
    return true;
}
}  // namespace

bool calibrateFullNow() { return calibrate(true); }
bool calibrateEmptyNow() { return calibrate(false); }
}  // namespace level
