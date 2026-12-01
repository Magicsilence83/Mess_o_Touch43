#pragma once
#include <Arduino.h>

#define FW_VERSION "T1.4"   // "T" = Touch-Variante, unabhängig von der V6-Nummerierung
#define HOSTNAME "oeltank"  // http://oeltank.local (wie V5/V6)
// Europa/Berlin inkl. Sommerzeit (wie V6). Wird schon vor dem Laden des Verlaufs gesetzt.
#define TZ_EU_BERLIN "CET-1CEST,M3.5.0,M10.5.0/3"
#define CAPACITY_MAX_L 100000.0f  // Obergrenze für den Tankinhalt (Plausibilitätsprüfung)

struct Settings {
    // Tankkalibrierung, wie V6 in config.csv: voll,leer,Tankinhalt
    float distFullMm = 400.0f;    // Abstand Sensor -> Öl bei vollem Tank (früher "o_max")
    float distEmptyMm = 1200.0f;  // Abstand Sensor -> Öl bei leerem Tank (früher "o_min")
    float capacityL = 4400.0f;    // Tankinhalt in Litern
    // Anzeige (neu in der Touch-Variante, im NVS gespeichert)
    uint8_t warnPct = 10;         // V6: langsames LED-Blinken unter 10 %
    uint8_t critPct = 5;          // V6: schnelles LED-Blinken unter 5 %
    uint16_t idleTimeoutS = 30;   // V6: Display 30 s an
    bool blinkInIdle = true;      // Warnanzeige im Ruhemodus (früher Blinken; Name wegen NVS/config.csv beibehalten)
    // Verlauf und Prognose
    bool chartLiters = false;     // Diagramm-Achse in Litern statt Prozent
    bool chartThresholds = true;  // Warn- und kritische Schwelle als Linien im Diagramm
    char plz[6] = "38364";        // Postleitzahl für die Wetterdaten der Prognose ("" = nur Monatsprofil)
    // Sensor: Ab diesem Abstand gilt eine Messung als "kein Echo" (der TOF10120 meldet dann ca.
    // 2000 mm). Solche Werte ergeben "Sensorfehler" statt eines falschen Nachfüll-Alarms.
    uint16_t noEchoMm = 1990;
};

namespace settings {
Settings &get();
// Plausibilitätsprüfung wie V6: leer mindestens 50 mm größer als voll, im Sensorbereich und
// unterhalb der "kein Echo"-Grenze, dazu Tankinhalt zwischen 1 und CAPACITY_MAX_L Litern
bool tankValid(const Settings &s);
constexpr uint16_t NO_ECHO_MIN = 500, NO_ECHO_MAX = 2000;  // erlaubter Bereich der "kein Echo"-Grenze
// config.csv (eine Zeile, ohne Kopfzeile). Die ersten drei Spalten sind wie bei V6:
//   voll,leer,Tankinhalt,warnung_pct,kritisch_pct,ruhemodus_s,blinken,diagramm_liter,diagramm_schwellen,plz,kein_echo_mm
//   z. B. 400.0,1200.0,4400.0,10,5,30,1,0,1,38364,1990
// Fehlende Spalten (z. B. eine V6-Datei) behalten ihren bisherigen Wert.
// Laden: config.csv auf der SD-Karte hat Vorrang (wie V6), sonst Kopie aus dem NVS
void load();
// Speichern: NVS + config.csv (überschreiben)
void save();
// Zählt bei jedem save() hoch. Die Oberfläche erkennt daran Änderungen, die z. B. über die
// Webseite gemacht wurden, und lädt ihre Eingabefelder neu.
uint32_t revision();
}
