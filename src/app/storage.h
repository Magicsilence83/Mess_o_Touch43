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

// config.csv: "voll,leer[,Tankinhalt]" (V6-Format, alte V5-Dateien mit zwei Werten werden gelesen)
bool readConfigCsv(float &full, float &empty, float &capacity);
void writeConfigCsv(float full, float empty, float capacity);

void loop();                   // Protokollierung wie V6: erster Eintrag sobald NTP-Zeit da ist, dann stündlich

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
