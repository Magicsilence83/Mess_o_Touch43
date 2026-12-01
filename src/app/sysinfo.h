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
const char *gitRev();         // Git-Stand des Builds, z. B. "6b2d2e7" ("+" = mit lokalen Änderungen)
const char *buildDate();      // Build-Datum TT.MM.JJJJ
String versionText();         // "T1.2 (6b2d2e7, 01.12.2026)"
}
