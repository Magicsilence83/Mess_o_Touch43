#pragma once
#include <Arduino.h>

// Firmware-Update über WLAN, auf zwei Wegen:
//  - Weboberfläche: http://oeltank/update, firmware.bin hochladen (web.cpp)
//  - VS Code / PlatformIO: Umgebung "ota" (ArduinoOTA, Port 3232)
// Beide sind nur aktiv, wenn in der wifi.txt eine Zeile "OTA;Passwort" steht. Das Passwort wird
// im NVS gespeichert und bleibt auch ohne SD-Karte erhalten.
namespace ota {
void setPassword(const String &pw);   // aus wifi.txt (net.cpp)
bool enabled();                       // Passwort gesetzt?
bool checkPassword(const String &pw); // mit kurzer Sperre nach falschem Passwort

// Anzeige während eines Updates (pct 0..100, -1 = Fehler); wird von main gesetzt, wenn es ein Display gibt
using StatusFn = void (*)(int pct, const char *text);
void onStatus(StatusFn fn);
void report(int pct, const char *text);

void begin();
void loop();
}
