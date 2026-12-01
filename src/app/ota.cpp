#include "ota.h"
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "net.h"
#include "settings.h"

namespace {
String password;
bool started = false;
ota::StatusFn statusFn = nullptr;
uint32_t lockedUntil = 0;

void loadPassword() {
    Preferences p;
    p.begin("ota", false);
    password = p.getString("pw", "");
    p.end();
}
}  // namespace

namespace ota {
void setPassword(const String &pw) {
    if (pw.isEmpty() || pw == password) return;
    password = pw;
    Preferences p;
    p.begin("ota", false);
    p.putString("pw", pw);
    p.end();
    Serial.println("[OTA] Passwort aus wifi.txt übernommen");
}

bool enabled() { return password.length() > 0; }

bool checkPassword(const String &pw) {
    if (!enabled() || (int32_t)(lockedUntil - millis()) > 0) return false;
    // Vergleich ohne frühen Abbruch, damit die Laufzeit nichts über das Passwort verrät
    bool ok = pw.length() == password.length();
    uint8_t diff = 0;
    for (size_t i = 0; i < pw.length() && i < password.length(); i++) diff |= pw[i] ^ password[i];
    ok = ok && diff == 0;
    if (!ok) lockedUntil = millis() + 3000;  // Raten bremsen
    return ok;
}

void onStatus(StatusFn fn) { statusFn = fn; }

void report(int pct, const char *text) {
    if (pct >= 0) Serial.printf("[OTA] %s %d %%\n", text, pct);
    else Serial.printf("[OTA] %s\n", text);
    if (statusFn) statusFn(pct, text);
}

void begin() {
    // gespeichertes Passwort laden, falls die wifi.txt (in net::begin()) keins geliefert hat
    if (password.isEmpty()) loadPassword();
    if (!enabled()) Serial.println("[OTA] aus: keine Zeile \"OTA;Passwort\" in wifi.txt");
}

void loop() {
    if (!enabled() || !net::connected()) return;
    if (!started) {
        started = true;
        ArduinoOTA.setHostname(HOSTNAME);
        ArduinoOTA.setPassword(password.c_str());
        ArduinoOTA.setMdnsEnabled(false);  // mDNS startet net.cpp; dort nur den Dienst ergänzen
        ArduinoOTA.setRebootOnSuccess(true);
        ArduinoOTA.onStart([] { report(0, "Update über WLAN"); });
        ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
            static int last = -1;
            int pct = total ? (int)(done * 100ULL / total) : 0;
            if (pct != last) {
                last = pct;
                report(pct, "Update über WLAN");
            }
        });
        ArduinoOTA.onEnd([] { report(100, "Update fertig, Neustart"); });
        ArduinoOTA.onError([](ota_error_t e) {
            static char msg[48];
            snprintf(msg, sizeof(msg), "Update fehlgeschlagen (Fehler %d)", (int)e);
            report(-1, msg);
        });
        ArduinoOTA.begin();
        MDNS.enableArduino(3232, true);
        Serial.println("[OTA] bereit (Port 3232 und http://" HOSTNAME "/update)");
    }
    ArduinoOTA.handle();
}
}  // namespace ota
