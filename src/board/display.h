#pragma once
#include <lvgl.h>

namespace display {
// Initialisiert RGB-Panel, LVGL, Display- und Touch-Treiber.
bool begin();
// Aufruf regelmäßig aus loop()
void loop();
}
