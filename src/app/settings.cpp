#include "settings.h"
#include <Preferences.h>
#include "storage.h"
#include "../sensor/TOF10120.h"

namespace {
Settings s;
Preferences prefs;
}  // namespace

namespace settings {
Settings &get() { return s; }

bool tankValid(const Settings &c) {
    return c.distFullMm >= TOF10120_MIN_MM && c.distEmptyMm <= TOF10120_MAX_MM &&
           c.distEmptyMm - c.distFullMm >= 50 && c.capacityL > 0;
}

void load() {
    prefs.begin("messo", true);
    s.distFullMm = prefs.getFloat("full", s.distFullMm);
    s.distEmptyMm = prefs.getFloat("empty", s.distEmptyMm);
    s.capacityL = prefs.getFloat("cap", s.capacityL);
    s.warnPct = prefs.getUChar("warn", s.warnPct);
    s.critPct = prefs.getUChar("crit", s.critPct);
    s.idleTimeoutS = prefs.getUShort("idle", s.idleTimeoutS);
    s.blinkInIdle = prefs.getBool("blink", s.blinkInIdle);
    prefs.end();

    Settings c = s;
    if (storage::readConfigCsv(c.distFullMm, c.distEmptyMm, c.capacityL)) {
        if (tankValid(c)) {
            s = c;
            Serial.printf("[CFG] config.csv: voll=%.0f mm, leer=%.0f mm, Inhalt=%.0f l\n", s.distFullMm, s.distEmptyMm,
                          s.capacityL);
        } else {
            Serial.println("[CFG] config.csv ungültig, verwende gespeicherte Werte");
        }
    }
    if (!tankValid(s)) s = Settings();  // Standardwerte 400 / 1200 / 4400
}

void save() {
    prefs.begin("messo", false);
    prefs.putFloat("full", s.distFullMm);
    prefs.putFloat("empty", s.distEmptyMm);
    prefs.putFloat("cap", s.capacityL);
    prefs.putUChar("warn", s.warnPct);
    prefs.putUChar("crit", s.critPct);
    prefs.putUShort("idle", s.idleTimeoutS);
    prefs.putBool("blink", s.blinkInIdle);
    prefs.end();
    storage::writeConfigCsv(s.distFullMm, s.distEmptyMm, s.capacityL);
}
}  // namespace settings
