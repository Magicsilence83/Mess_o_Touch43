#include "settings.h"
#include <Preferences.h>
#include "storage.h"
#include "../sensor/TOF10120.h"

namespace {
Settings s;
Preferences prefs;
uint32_t rev = 0;
}  // namespace

namespace settings {
Settings &get() { return s; }
uint32_t revision() { return rev; }

bool tankValid(const Settings &c) {
    return c.distFullMm >= TOF10120_MIN_MM && c.distEmptyMm <= TOF10120_MAX_MM && c.distEmptyMm < c.noEchoMm &&
           c.distEmptyMm - c.distFullMm >= 50 && c.capacityL >= 1 && c.capacityL <= CAPACITY_MAX_L;
}

// Liest eine config.csv-Zeile in c. false = weniger als die drei V6-Pflichtspalten.
bool parseConfigLine(const char *line, Settings &c) {
    float full, empty, cap;
    int warn, crit, idle, blink, liters, thresh;
    char plz[8] = "";
    int n = sscanf(line, " %f , %f , %f , %d , %d , %d , %d , %d , %d , %7[0-9]", &full, &empty, &cap, &warn, &crit,
                   &idle, &blink, &liters, &thresh, plz);
    if (n < 2) return false;
    c.distFullMm = full;
    c.distEmptyMm = empty;
    if (n >= 3 && cap > 0) c.capacityL = cap;
    if (n >= 4) c.warnPct = constrain(warn, 1, 50);
    if (n >= 5) c.critPct = constrain(crit, 1, (int)c.warnPct);
    if (n >= 6) c.idleTimeoutS = constrain(idle, 10, 600);
    if (n >= 7) c.blinkInIdle = blink != 0;
    if (n >= 8) c.chartLiters = liters != 0;
    if (n >= 9) {
        c.chartThresholds = thresh != 0;
        // 10. Spalte leer = keine Wetterdaten, nur Monatsprofil
        strlcpy(c.plz, n >= 10 && strlen(plz) == 5 ? plz : "", sizeof(c.plz));
    }
    // 11. Spalte "kein Echo ab mm" einzeln suchen, weil die PLZ davor leer sein darf
    const char *p = line;
    for (int col = 1; col < 11 && p; col++) {
        p = strchr(p, ',');
        if (p) p++;
    }
    if (p) {
        int ne = atoi(p);
        if (ne > 0) c.noEchoMm = constrain(ne, (int)NO_ECHO_MIN, (int)NO_ECHO_MAX);
    }
    return true;
}

void load() {
    prefs.begin("messo", false);  // schreibbar öffnen: legt den Namensraum beim ersten Start an
    s.distFullMm = prefs.getFloat("full", s.distFullMm);
    s.distEmptyMm = prefs.getFloat("empty", s.distEmptyMm);
    s.capacityL = prefs.getFloat("cap", s.capacityL);
    s.warnPct = prefs.getUChar("warn", s.warnPct);
    s.critPct = prefs.getUChar("crit", s.critPct);
    s.idleTimeoutS = prefs.getUShort("idle", s.idleTimeoutS);
    s.blinkInIdle = prefs.getBool("blink", s.blinkInIdle);
    s.chartLiters = prefs.getBool("cliters", s.chartLiters);
    s.chartThresholds = prefs.getBool("cthresh", s.chartThresholds);
    if (prefs.isKey("plz")) prefs.getString("plz", s.plz, sizeof(s.plz));
    s.noEchoMm = constrain(prefs.getUShort("noecho", s.noEchoMm), NO_ECHO_MIN, NO_ECHO_MAX);
    prefs.end();

    char line[128];
    Settings c = s;
    if (storage::readConfigLine(line, sizeof(line)) && parseConfigLine(line, c)) {
        if (tankValid(c)) {
            s = c;
            Serial.printf("[CFG] config.csv: voll=%.0f mm, leer=%.0f mm, Inhalt=%.0f l, PLZ=%s\n", s.distFullMm,
                          s.distEmptyMm, s.capacityL, s.plz);
        } else {
            Serial.println("[CFG] config.csv ungültig, verwende gespeicherte Werte");
        }
    }
    if (!tankValid(s)) {  // Standardwerte 400 / 1200 / 4400, Anzeige-Einstellungen bleiben
        Settings d;
        s.distFullMm = d.distFullMm;
        s.distEmptyMm = d.distEmptyMm;
        s.capacityL = d.capacityL;
        if (!tankValid(s)) s.noEchoMm = d.noEchoMm;  // Grenze lag unter dem Abstand "leer"
    }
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
    prefs.putBool("cliters", s.chartLiters);
    prefs.putBool("cthresh", s.chartThresholds);
    prefs.putString("plz", s.plz);
    prefs.putUShort("noecho", s.noEchoMm);
    prefs.end();
    char line[128];
    snprintf(line, sizeof(line), "%.1f,%.1f,%.1f,%u,%u,%u,%d,%d,%d,%s,%u\n", s.distFullMm, s.distEmptyMm, s.capacityL,
             s.warnPct, s.critPct, s.idleTimeoutS, s.blinkInIdle, s.chartLiters, s.chartThresholds, s.plz, s.noEchoMm);
    storage::writeConfigLine(line);
    rev++;
}
}  // namespace settings
