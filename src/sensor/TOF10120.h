#ifndef TOF10120_H
#define TOF10120_H

#include <Arduino.h>
#include <Wire.h>

// 7-Bit-I2C-Adresse des TOF10120 (8-Bit: 0xA4)
#define TOF10120_ADDRESS 0x52

// Gültiger Messbereich laut Datenblatt (ca. 100 - 1800 mm). Alles außerhalb
// (z. B. 0 oder 0xFFFF bei fehlendem Echo) wird als ungültig verworfen.
#define TOF10120_MIN_MM 10
#define TOF10120_MAX_MM 2000

// Prüft, ob der Sensor am I2C-Bus antwortet. Wire.begin() muss vorher aufgerufen sein.
bool initTOF10120();

// Liest einen einzelnen Distanzwert. Gibt false zurück, wenn der Sensor nicht
// antwortet oder der Wert außerhalb des gültigen Bereichs liegt.
bool readTOF10120(uint16_t& distanceMm);

// Liest mehrere Werte und liefert den Median (robust gegen Ausreißer).
// Gibt false zurück, wenn weniger als die Hälfte der Messungen gültig war.
bool readTOF10120Median(uint16_t& distanceMm, uint8_t samples = 5);

#endif // TOF10120_H
