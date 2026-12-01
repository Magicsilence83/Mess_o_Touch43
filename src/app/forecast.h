#pragma once
#include <Arduino.h>
#include <time.h>

// Verbrauchsprognose für eine reine Heizungsanlage.
//
// Der Ölverbrauch hängt fast nur von der Außentemperatur ab. Gemessen wird er deshalb in
// "Litern pro Gradtag" (Gradtagzahl G20/15: an jedem Tag mit einem Tagesmittel unter 15 °C
// zählt 20 °C minus Tagesmittel). Dieser Faktor wird aus dem eigenen Verlauf gelernt und im
// NVS gespeichert, damit er auch im Sommer (fast kein Verbrauch) erhalten bleibt.
//
// Für die Zukunft werden die Gradtage so bestimmt:
//  1. Wetterdaten (P2): echte Tagesmittel der letzten 92 Tage und Vorhersage der nächsten
//     16 Tage von Open-Meteo für die Postleitzahl aus den Einstellungen.
//  2. Monatsprofil (P1, Rückfallebene): langjährige mittlere Gradtage je Monat in Deutschland.
//     Wird für alle Tage ohne Wetterdaten verwendet, also auch, wenn kein Internet da ist.
namespace forecast {
enum class Source { None, Profile, Weather };

struct Result {
    bool valid = false;          // false = noch zu wenig Verlaufsdaten
    Source source = Source::None;
    float litersPerKd = 0;       // gelernter Verbrauch je Gradtag
    int daysToWarn = -1;         // -1 = bereits erreicht oder länger als 2 Jahre
    int daysToCrit = -1;
    int daysToEmpty = -1;
    bool warnReached = false;    // Schwelle schon unterschritten
    bool critReached = false;
};

void begin();
void loop();                     // holt Wetterdaten im Hintergrund, rechnet stündlich neu
const Result &current();
const char *sourceText();        // z. B. "Wetterdaten Salzgitter" oder "Monatsprofil"
String statusText();             // für die Info-Karte (Standort, letzter Abruf, Faktor)
void locationChanged();          // nach Änderung der PLZ: Standort neu suchen
void requestRecalc();            // nach geänderten Schwellen neu rechnen

// Außentemperatur aus den Wetterdaten (stündlich abgerufen). false = keine Wetterdaten.
// Einzelne Werte können NAN sein.
bool weatherNow(float &current, float &todayMin, float &todayMax);

// Vorhergesagter Füllstand in Prozent in `day` Tagen (0 = heute). < 0, wenn keine Prognose.
float projectedPct(int day);
constexpr int MAX_DAYS = 730;
}
