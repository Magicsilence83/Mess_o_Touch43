#pragma once
#include <Arduino.h>

namespace net {
constexpr int MAX_NETWORKS = 5;

void begin();
void loop();                       // nicht blockierend: Verbindungsaufbau reihum

bool connected();
String ssid();
int rssi();
String ip();
bool timeSynced();

// Gespeicherte Netzwerke (NVS)
int networkCount();
String networkSsid(int i);
void addNetwork(const String &ssid, const String &pass);  // ersetzt gleichnamiges
void removeNetwork(int i);

// Asynchroner Scan für die Touch-Einrichtung
void startScan();
int scanResult();                  // -1 läuft, -2 nicht gestartet, sonst Anzahl
String scanSsid(int i);
int scanRssi(int i);
bool scanEncrypted(int i);
}
