// Vorlage für die WLAN-Zugangsdaten.
// Kopiere diese Datei nach "include/secrets.h" und trage deine Netzwerke ein.
// "include/secrets.h" steht in .gitignore und wird NICHT ins Repository übernommen.
#pragma once

// Gleiches Format wie Mess-o V6: deine V6-secrets.h kann direkt kopiert werden.
// Die Netzwerke werden beim ersten Start ins NVS übernommen; weitere Netze
// kannst du jederzeit am Touchscreen unter Einstellungen > WLAN hinzufügen.
// Ohne secrets.h startet die Firmware trotzdem (WLAN dann nur über den Touchscreen).
// Die Netzwerke werden der Reihe nach probiert.
static const char* const WIFI_SSIDS[]     = { "MeinWLAN",   "ZweitesWLAN" };
static const char* const WIFI_PASSWORDS[] = { "Passwort1",  "Passwort2"   };
