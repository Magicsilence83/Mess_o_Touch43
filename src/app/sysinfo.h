#pragma once
#include <Arduino.h>

// Neustart-Diagnose: Grund des letzten Neustarts und Zähler seit dem letzten Firmware-Update.
// So lassen sich Abstürze (Absturz, Watchdog, Unterspannung) von gewollten Neustarts
// (Einschalten, Reset-Taste, Update) unterscheiden.
namespace sysinfo {
void begin();                 // ganz am Anfang von setup() aufrufen
const char *resetReason();    // z. B. "Einschalten/Reset-Taste", "Absturz", "Watchdog"
bool lastWasCrash();
uint32_t bootCount();         // Starts seit dem letzten Firmware-Update
uint32_t crashCount();        // davon durch Absturz, Watchdog oder Unterspannung
}
