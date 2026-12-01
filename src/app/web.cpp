// Webserver – gleiche Schnittstelle wie Mess-o V6, plus Verlauf (/api/history).
#include "web.h"
#include <Update.h>
#include <WebServer.h>
#include <math.h>
#include <sys/stat.h>
#include "forecast.h"
#include "level.h"
#include "net.h"
#include "ota.h"
#include "settings.h"
#include "storage.h"
#include "sysinfo.h"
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
    // Außentemperatur aus den Wetterdaten ("null", wenn unbekannt)
    float tNow = NAN, tMin = NAN, tMax = NAN;
    forecast::weatherNow(tNow, tMin, tMax);
    auto num = [](float v, char *out) {
        if (isnan(v)) strcpy(out, "null");
        else snprintf(out, 12, "%.1f", v);
    };
    char sNow[12], sMin[12], sMax[12];
    num(tNow, sNow);
    num(tMin, sMin);
    num(tMax, sMax);
    char json[1000];
    // Felder 1:1 wie V6, ergänzt um state, warnPct, critPct, avgPerDay und die Prognose
    int len = snprintf(json, sizeof(json),
             "{\"version\":\"%s\",\"valid\":%s,\"distance\":%u,\"percent\":%.1f,\"liters\":%.0f,"
             "\"capacity\":%.0f,\"distFull\":%.0f,\"distEmpty\":%.0f,\"time\":\"%s\","
             "\"rssi\":%d,\"sd\":%s,\"uptime\":%lu,"
             "\"state\":\"%s\",\"level\":%d,\"warnPct\":%u,\"critPct\":%u,\"avgPerDay\":%.2f,"
             "\"forecastWarn\":\"%s\",\"forecastEmpty\":\"%s\",\"forecastSource\":\"%s\","
             "\"outdoorTemp\":%s,\"tempMin\":%s,\"tempMax\":%s,"
             "\"build\":\"%s\",\"resetReason\":\"%s\",\"boots\":%lu,\"crashes\":%lu,\"ota\":%s}",
             FW_VERSION, r.valid ? "true" : "false", r.distance, r.pct, r.liters, s.capacityL, s.distFullMm,
             s.distEmptyMm, ts, net::rssi(), storage::sdOk() ? "true" : "false", (unsigned long)(millis() / 1000),
             level::stateText(level::state()), (int)level::state(), s.warnPct, s.critPct, storage::avgPerDay(7),
             dWarn, dEmpty, forecast::sourceText(), sNow, sMin, sMax, sysinfo::versionText().c_str(), sysinfo::resetReason(),
             (unsigned long)sysinfo::bootCount(), (unsigned long)sysinfo::crashCount(), ota::enabled() ? "true" : "false");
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

// ---------- Firmware-Update über die Weboberfläche ----------
const char UPDATE_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Firmware-Update</title>
<style>body{font-family:system-ui,sans-serif;background:#161a26;color:#e8ebf2;margin:0;padding:16px}
main{max-width:520px;margin:auto}.card{background:#20263a;border-radius:12px;padding:16px}
input,button{font-size:1rem;margin:6px 0;width:100%;box-sizing:border-box;padding:8px}
progress{width:100%;height:18px}.muted{color:#9aa3b8}a{color:#8ab4ff}</style></head>
<body><main><h1>Firmware-Update</h1><div class="card">
<p class="muted">Datei <b>firmware.bin</b> aus dem GitHub-Download wählen (nicht die factory.bin).
Das Passwort steht in der wifi.txt in der Zeile <code>OTA;Passwort</code>.</p>
<input type="file" id="f" accept=".bin"><input type="password" id="pw" placeholder="OTA-Passwort">
<button id="go">Hochladen und installieren</button><progress id="p" max="100" value="0"></progress>
<p id="msg"></p><p><a href="/">Zurück zur Übersicht</a></p></div></main>
<script>
document.getElementById('go').onclick = () => {
  const f = document.getElementById('f').files[0], msg = document.getElementById('msg');
  if (!f) { msg.textContent = 'Bitte zuerst die firmware.bin wählen.'; return; }
  const x = new XMLHttpRequest(), d = new FormData();
  d.append('firmware', f, f.name);
  x.open('POST', '/api/update');
  x.setRequestHeader('X-OTA-Password', document.getElementById('pw').value);
  x.upload.onprogress = e => { if (e.lengthComputable) document.getElementById('p').value = e.loaded * 100 / e.total; };
  x.onload = () => { msg.textContent = x.responseText; if (x.status == 200) setTimeout(() => location.href = '/', 20000); };
  x.onerror = () => { msg.textContent = 'Verbindung abgebrochen'; };
  msg.textContent = 'Wird übertragen …';
  x.send(d);
};
</script></body></html>)HTML";

bool updateAllowed = false;
uint32_t restartAt = 0;

void handleUpdateUpload() {
    HTTPUpload &u = server.upload();
    if (u.status == UPLOAD_FILE_START) {
        updateAllowed = requestFromOwnPage() && ota::checkPassword(server.header("X-OTA-Password"));
        if (!updateAllowed) return;
        ota::report(0, "Update über Webseite");
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) ota::report(-1, Update.errorString());
    } else if (!updateAllowed) {
        return;
    } else if (u.status == UPLOAD_FILE_WRITE) {
        if (!Update.hasError() && Update.write(u.buf, u.currentSize) != u.currentSize) ota::report(-1, Update.errorString());
        static int last = -1;
        int pct = server.clientContentLength() > 0 ? (int)(u.totalSize * 100ULL / server.clientContentLength()) : 0;
        if (pct / 5 != last) {  // Anzeige nur alle 5 %
            last = pct / 5;
            ota::report(pct, "Update über Webseite");
        }
    } else if (u.status == UPLOAD_FILE_END) {
        if (!Update.hasError() && !Update.end(true)) ota::report(-1, Update.errorString());
    } else if (u.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        ota::report(-1, "Update abgebrochen");
    }
}

void handleUpdateDone() {
    server.sendHeader("Connection", "close");
    if (!updateAllowed) {
        server.send(403, "text/plain; charset=utf-8",
                    ota::enabled() ? "Passwort falsch (oder zu schnell wiederholt)"
                                   : "Update gesperrt: in der wifi.txt fehlt die Zeile OTA;Passwort");
        return;
    }
    updateAllowed = false;
    if (Update.hasError() || !Update.isFinished()) {
        String err = String("Update fehlgeschlagen: ") + Update.errorString();
        server.send(500, "text/plain; charset=utf-8", err);
        return;
    }
    ota::report(100, "Update fertig, Neustart");
    server.send(200, "text/plain; charset=utf-8", "Update erfolgreich. Das Gerät startet neu, die Seite lädt in 20 s neu.");
    restartAt = millis() + 1000;  // Antwort erst noch zustellen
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
    static const char *headers[] = {"Origin", "X-OTA-Password"};
    server.collectHeaders(headers, 2);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/config", HTTP_POST, handleConfigPost);
    server.on("/api/history", HTTP_GET, handleHistory);
    server.on("/update", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", UPDATE_HTML); });
    server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
    server.on("/measurements.csv", HTTP_GET, [] {
        if (sdFileExists("measurements.csv")) sendSdFile("measurements.csv", "text/csv");
        else server.send(404, "text/plain", "Noch keine Messwerte gespeichert");
    });
    server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
    server.begin();
}

void loop() {
    server.handleClient();
    if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
}
}  // namespace web
