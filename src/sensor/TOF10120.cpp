#include "TOF10120.h"

bool initTOF10120() {
    Wire.beginTransmission(TOF10120_ADDRESS);
    bool ok = (Wire.endTransmission() == 0);
    Serial.println(ok ? F("TOF10120 verbunden.") : F("Verbindung zum TOF10120 fehlgeschlagen."));
    return ok;
}

bool readTOF10120(uint16_t& distanceMm) {
    Wire.beginTransmission(TOF10120_ADDRESS);
    Wire.write(0x00); // Register 0x00: gefilterte Distanz in mm
    if (Wire.endTransmission() != 0) {
        return false;
    }
    delay(1);
    if (Wire.requestFrom((uint8_t)TOF10120_ADDRESS, (uint8_t)2) != 2 || Wire.available() < 2) {
        while (Wire.available()) Wire.read(); // Puffer leeren
        return false;
    }
    uint16_t value = ((uint16_t)Wire.read() << 8) | Wire.read();
    if (value < TOF10120_MIN_MM || value > TOF10120_MAX_MM) {
        return false;
    }
    distanceMm = value;
    return true;
}

bool readTOF10120Median(uint16_t& distanceMm, uint8_t samples) {
    if (samples == 0) samples = 1;
    if (samples > 15) samples = 15;

    uint16_t values[15];
    uint8_t count = 0;
    for (uint8_t i = 0; i < samples; i++) {
        uint16_t v;
        if (readTOF10120(v)) {
            values[count++] = v;
        }
        delay(20);
    }
    if (count == 0 || count * 2 < samples) {
        return false;
    }

    // Insertion-Sort (wenige Werte)
    for (uint8_t i = 1; i < count; i++) {
        uint16_t key = values[i];
        int8_t j = i - 1;
        while (j >= 0 && values[j] > key) {
            values[j + 1] = values[j];
            j--;
        }
        values[j + 1] = key;
    }
    distanceMm = values[count / 2];
    return true;
}
