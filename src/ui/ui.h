#pragma once
#include <lvgl.h>

namespace ui {
void begin();
void loop();               // aktualisiert Anzeigen (alle 500 ms)
void showIdle(bool idle);  // Ruhebildschirm ein/aus
void setBlank(bool blank); // ganzer Bildschirm schwarz (statt Beleuchtung aus, siehe power.cpp)
void showUpdate(int pct, const char *text);  // Fortschritt eines Firmware-Updates, pct < 0 = Fehler
}
