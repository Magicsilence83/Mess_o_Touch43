#pragma once
#include <Arduino.h>

namespace gt911 {
bool begin();                              // Reset über CH422G, Adresse 0x5D/0x14 ermitteln
bool read(uint16_t &x, uint16_t &y);       // true = Finger liegt auf
uint8_t address();
}
