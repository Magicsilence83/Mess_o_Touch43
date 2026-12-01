#pragma once
#include <Arduino.h>
#include <time.h>

struct Sample {
    time_t t;
    float mm;
    float pct;
    float liters;
};

namespace storage {
bool begin();                  // SD-Karte mounten, Verlauf laden
bool sdOk();
uint64_t sdFreeBytes();

// config.csv: erste Zeile lesen bzw. Datei mit einer Zeile überschreiben (Format siehe settings.h)
bool readConfigLine(char *buf, size_t len);
void writeConfigLine(const char *line);

void loop();                   // ein Eintrag pro Stunde zur vollen Stunde; fehlt er nach einem Neustart, sofort

// Verlauf im RAM (PSRAM), neueste zuletzt
size_t historyCount();
const Sample &historyAt(size_t i);    // 0 = ältester
// Verbrauch: Summe der Abnahmen der letzten `hours` Stunden in Litern (Nachfüllungen werden ignoriert)
float consumptionLiters(uint32_t hours);
// Durchschnittlicher Tagesverbrauch über die letzten `days` Tage, < 0 wenn zu wenig Daten
float avgPerDay(uint32_t days);

// Für den Webserver: Datei abschnittsweise lesen
using ChunkFn = void (*)(const char *data, size_t len, void *ctx);
bool streamFile(const char *name, ChunkFn fn, void *ctx);
}
