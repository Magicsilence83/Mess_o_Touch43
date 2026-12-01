// Webserver – gleiche Schnittstelle wie Mess-o V6, plus Verlauf (/api/history).
#include "web.h"
#include <WebServer.h>
#include <sys/stat.h>
#include "forecast.h"
#include "level.h"
#include "net.h"
#include "settings.h"
#include "storage.h"
#include "../board/board.h"
#include "web_page.h"  // beim Build aus 4SD/index.html erzeugt (tools/embed_html.py)

namespace {
WebServer server(80);

void sendChunk(const char *d, size_t n, void *) { server.sendContent(d, n); }

bool sdFileExists(const char *name) {
    char path[64];
    snprintf(path, sizeof(path), SD_MOUNT_POINT "/%s", name);
    struct stat st;
    return storage::sdOk() && stat(path, &st) == 0;
}

void sendSdFile(const char *name, const char *mime) {
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, mime, "");
    storage::streamFile(name, sendChunk, nullptr);
    server.sendContent("");
}

void handleRoot() {
    // Eine index.html auf der SD-Karte hat Vorrang (Anpassung ohne Neu-Flashen, wie V6)
    if (sdFileExists("index.html")) sendSdFile("index.html", "text/html; charset=utf-8");
    else server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleStatus() {
    const Reading &r = level::current();
    const Settings &s = settings::get();
    char ts[24] = "";
    if (net::timeSynced()) {
        time_t now = time(nullptr);
        struct tm tm;
        localtime_r(&now, &tm);
        strftime(ts, sizeof(ts), "%d.%m.%Y %H:%M:%S", &tm);
    }
    // Prognose als Datum (leer = keine Prognose bzw. Schwelle schon erreicht oder > 2 Jahre)
    const forecast::Result &fc = forecast::current();
    auto fcDate = [&](int days, char *out, size_t len) {
        out[0] = 0;
        if (!fc.valid || days < 0) return;
        time_t t = time(nullptr) + (time_t)days * 86400;
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(out, len, "%d.%m.%Y", &tm);
    };
    char dWarn[12], dEmpty[12];
    fcDate(fc.daysToWarn, dWarn, sizeof(dWarn));
    fcDate(fc.daysToEmpty, dEmpty, sizeof(dEmpty));
    char json[700];
    // Felder 1:1 wie V6, ergänzt um state, warnPct, critPct, avgPerDay und die Prognose
    int len = snprintf(json, sizeof(json),
             "{\"version\":\"%s\",\"valid\":%s,\"distance\":%u,\"percent\":%.1f,\"liters\":%.0f,"
             "\"capacity\":%.0f,\"distFull\":%.0f,\"distEmpty\":%.0f,\"time\":\"%s\","
             "\"rssi\":%d,\"sd\":%s,\"uptime\":%lu,"
             "\"state\":\"%s\",\"level\":%d,\"warnPct\":%u,\"critPct\":%u,\"avgPerDay\":%.2f,"
             "\"forecastWarn\":\"%s\",\"forecastEmpty\":\"%s\",\"forecastSource\":\"%s\"}",
             FW_VERSION, r.valid ? "true" : "false", r.distance, r.pct, r.liters, s.capacityL, s.distFullMm,
             s.distEmptyMm, ts, net::rssi(), storage::sdOk() ? "true" : "false", (unsigned long)(millis() / 1000),
             level::stateText(level::state()), (int)level::state(), s.warnPct, s.critPct, storage::avgPerDay(7),
             dWarn, dEmpty, forecast::sourceText());
    if (len < 0 || len >= (int)sizeof(json)) {
        server.send(500, "text/plain", "Status zu lang");
        return;
    }
    server.send(200, "application/json", json);
}

// Schutz vor fremden Webseiten (CSRF und DNS-Rebinding): Eine Seite aus dem Internet, die im
// Browser eines Geräts im Heimnetz geöffnet ist, könnte sonst per Formular die Kalibrierung
// verstellen. Erlaubt sind nur Anfragen an die eigene Adresse (Host) und, falls der Browser
// einen Origin mitschickt, nur von der eigenen Webseite. Werkzeuge wie curl senden keinen
// Origin und funktionieren weiterhin.
bool requestFromOwnPage() {
    String host = server.hostHeader();
    host.toLowerCase();
    int colon = host.indexOf(':');
    String hostOnly = colon >= 0 ? host.substring(0, colon) : host;
    if (hostOnly.endsWith(".")) hostOnly.remove(hostOnly.length() - 1);
    // IP-Adresse, "oeltank", "oeltank.local" oder ein Name aus dem Router, z. B. "oeltank.fritz.box"
    bool hostOk = hostOnly == net::ip() || hostOnly == HOSTNAME || hostOnly.startsWith(HOSTNAME ".");
    if (!hostOk) return false;
    if (!server.hasHeader("Origin")) return true;
    String origin = server.header("Origin");
    origin.toLowerCase();
    return origin == "http://" + host;
}

void handleConfigPost() {
    if (!requestFromOwnPage()) {
        server.send(403, "text/plain", "Aenderungen sind nur ueber die Webseite des Geraets erlaubt");
        return;
    }
    if (!server.hasArg("full") || !server.hasArg("empty") || !server.hasArg("capacity")) {
        server.send(400, "text/plain", "Parameter full, empty, capacity fehlen");
        return;
    }
    Settings c = settings::get();
    c.distFullMm = server.arg("full").toFloat();
    c.distEmptyMm = server.arg("empty").toFloat();
    c.capacityL = server.arg("capacity").toFloat();
    if (!settings::tankValid(c)) {
        server.send(400, "text/plain", "Ungueltige Werte (leer muss mind. 50 mm groesser als voll sein, Tankinhalt 1 bis 100000 l)");
        return;
    }
    settings::get() = c;
    settings::save();
    level::measureNow();
    forecast::requestRecalc();
    server.send(storage::sdOk() ? 200 : 500, "text/plain",
                storage::sdOk() ? "OK" : "Werte uebernommen, aber Speichern auf SD fehlgeschlagen");
}

void handleHistory() {
    uint32_t hours = server.hasArg("hours") ? server.arg("hours").toInt() : 168;
    time_t from = time(nullptr) - (time_t)hours * 3600;
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "[");
    bool first = true;
    char buf[64];
    for (size_t i = 0; i < storage::historyCount(); i++) {
        const Sample &s = storage::historyAt(i);
        if (s.t < from) continue;
        int n = snprintf(buf, sizeof(buf), "%s[%ld,%.1f,%.0f]", first ? "" : ",", (long)s.t, s.pct, s.liters);
        server.sendContent(buf, n);
        first = false;
    }
    server.sendContent("]");
    server.sendContent("");
}
}  // namespace

namespace web {
void begin() {
    static const char *headers[] = {"Origin"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/config", HTTP_POST, handleConfigPost);
    server.on("/api/history", HTTP_GET, handleHistory);
    server.on("/measurements.csv", HTTP_GET, [] {
        if (sdFileExists("measurements.csv")) sendSdFile("measurements.csv", "text/csv");
        else server.send(404, "text/plain", "Noch keine Messwerte gespeichert");
    });
    server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
    server.begin();
}

void loop() { server.handleClient(); }
}  // namespace web
