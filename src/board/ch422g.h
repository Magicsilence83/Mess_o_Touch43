#pragma once
#include <Arduino.h>

// Minimaler Treiber für den CH422G-IO-Expander des Boards.
namespace ch422g {
bool begin();                 // Ausgänge aktivieren, Grundzustand setzen
void set(uint8_t mask, bool high);
void setBacklight(bool on);   // Hintergrundbeleuchtung nur an/aus (kein PWM auf diesem Board)
bool backlight();
}
