#include "net.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_sntp.h>
#include "settings.h"
#if __has_include("secrets.h")
#include "secrets.h"
#endif

namespace {
struct Net { String ssid, pass; };
Net nets[net::MAX_NETWORKS];
int netCount = 0;
int tryIndex = 0;
uint32_t lastAttempt = 0;
bool wasConnected = false;
bool mdnsStarted = false;
bool paused = false;  // WLAN-Dialog offen: keine Verbindungsversuche, damit der Scan klappt
constexpr uint32_t ATTEMPT_MS = 12000;

void saveNets() {
    Preferences p;
    p.begin("wifi", false);
    p.clear();
    p.putBool("seeded", true);  // secrets.h wurde bereits übernommen (auch wenn die Liste jetzt leer ist)
    p.putUChar("n", netCount);
    for (int i = 0; i < netCount; i++) {
        p.putString(("s" + String(i)).c_str(), nets[i].ssid);
        p.putString(("p" + String(i)).c_str(), nets[i].pass);
    }
    p.end();
}

void loadNets() {
    Preferences p;
    p.begin("wifi", false);  // schreibbar öffnen: legt den Namensraum beim ersten Start an
    netCount = min<int>(p.getUChar("n", 0), net::MAX_NETWORKS);
    bool seeded = p.getBool("seeded", netCount > 0);
    for (int i = 0; i < netCount; i++) {
        nets[i].ssid = p.getString(("s" + String(i)).c_str(), "");
        nets[i].pass = p.getString(("p" + String(i)).c_str(), "");
    }
    p.end();
#if __has_include("secrets.h")
    // Netzwerke aus include/secrets.h (gleiches Format wie V6) nur beim allerersten Start übernehmen.
    // Hat der Benutzer später alle Netze am Display gelöscht, bleibt die Liste leer.
    if (!seeded) {
        constexpr size_t n = sizeof(WIFI_SSIDS) / sizeof(WIFI_SSIDS[0]);
        static_assert(sizeof(WIFI_SSIDS) == sizeof(WIFI_PASSWORDS), "Anzahl SSIDs und Passwörter muss gleich sein");
        for (size_t i = 0; i < n && netCount < net::MAX_NETWORKS; i++) nets[netCount++] = {WIFI_SSIDS[i], WIFI_PASSWORDS[i]};
        saveNets();
    }
#endif
}

void tryNext() {
    if (netCount == 0) return;
    tryIndex %= netCount;
    Serial.printf("[WLAN] Verbinde mit \"%s\"…\n", nets[tryIndex].ssid.c_str());
    WiFi.disconnect();
    WiFi.begin(nets[tryIndex].ssid.c_str(), nets[tryIndex].pass.c_str());
    tryIndex++;
    lastAttempt = millis();
}
}  // namespace

namespace net {
void begin() {
    loadNets();
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.setAutoReconnect(true);
    configTzTime(TZ_EU_BERLIN, "pool.ntp.org", "de.pool.ntp.org");
    tryNext();
}

void loop() {
    bool c = WiFi.status() == WL_CONNECTED;
    if (c && !wasConnected) {
        Serial.printf("[WLAN] Verbunden mit %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
        if (!mdnsStarted && MDNS.begin(HOSTNAME)) {
            MDNS.addService("http", "tcp", 80);
            mdnsStarted = true;
        }
    }
    wasConnected = c;
    if (c || paused) return;
    // während eines Scans nicht neu verbinden
    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
    if (millis() - lastAttempt > ATTEMPT_MS) tryNext();
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
String ssid() { return connected() ? WiFi.SSID() : String(); }
int rssi() { return connected() ? WiFi.RSSI() : 0; }
String ip() { return connected() ? WiFi.localIP().toString() : String("–"); }
bool timeSynced() { return time(nullptr) > 1700000000; }

int networkCount() { return netCount; }
String networkSsid(int i) { return i >= 0 && i < netCount ? nets[i].ssid : String(); }

void addNetwork(const String &s, const String &p) {
    int idx = -1;
    for (int i = 0; i < netCount; i++)
        if (nets[i].ssid == s) idx = i;
    if (idx < 0) {
        if (netCount >= MAX_NETWORKS) {  // ältesten verdrängen
            for (int i = 1; i < netCount; i++) nets[i - 1] = nets[i];
            netCount--;
        }
        idx = netCount++;
    }
    nets[idx] = {s, p};
    saveNets();
    tryIndex = idx;
    tryNext();
}

void removeNetwork(int i) {
    if (i < 0 || i >= netCount) return;
    for (int j = i + 1; j < netCount; j++) nets[j - 1] = nets[j];
    netCount--;
    saveNets();
}

void setPaused(bool p) {
    if (p == paused) return;
    paused = p;
    // Ein laufender Verbindungsversuch blockiert den Scan, daher abbrechen.
    if (paused && WiFi.status() != WL_CONNECTED) WiFi.disconnect();
    if (!paused) lastAttempt = millis() - ATTEMPT_MS;  // gleich wieder versuchen
}

bool startScan() {
    WiFi.scanDelete();
    return WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
}
int scanResult() {
    int n = WiFi.scanComplete();
    return n == WIFI_SCAN_FAILED ? -2 : n;
}
String scanSsid(int i) { return WiFi.SSID(i); }
int scanRssi(int i) { return WiFi.RSSI(i); }
bool scanEncrypted(int i) { return WiFi.encryptionType(i) != WIFI_AUTH_OPEN; }
}  // namespace net
