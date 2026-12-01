#include "forecast.h"
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <math.h>
#include "level.h"
#include "net.h"
#include "settings.h"
#include "storage.h"

namespace {
// ---------- Monatsprofil (P1) ----------
// Langjährige mittlere Gradtagzahl G20/15 je Monat für Deutschland (Kd, Summe ca. 3.440 Kd/Jahr).
constexpr float PROFILE_KD[12] = {579, 495, 446, 300, 145, 47, 17, 20, 112, 293, 438, 550};
constexpr int DAYS_IN_MONTH[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

float profileKdPerDay(int month) { return PROFILE_KD[month] / DAYS_IN_MONTH[month]; }

// Gradtage eines Tages aus dem Tagesmittel (G20/15)
float kdFromTemp(float t) { return t < 15.0f ? 20.0f - t : 0.0f; }

// ---------- Wetterdaten (P2) ----------
constexpr int WX_PAST = 92, WX_FUTURE = 16, WX_DAYS = WX_PAST + WX_FUTURE;
struct Weather {
    bool valid = false;
    time_t day0 = 0;           // Mitternacht (Ortszeit) des ersten Tages
    float temp[WX_DAYS];       // Tagesmittel, NAN = fehlt
    float tmin[WX_DAYS], tmax[WX_DAYS];
    float current = NAN;       // aktuelle Außentemperatur
    int count = 0;
    time_t fetched = 0;
};
Weather wx;

struct Location {
    char plz[6] = "";
    float lat = 0, lon = 0;
    char name[48] = "";
};
Location loc;

// Ergebnis der Hintergrundabfrage (wird nur vom Task geschrieben, solange busy == true)
struct FetchJob {
    char plz[6];
    bool needGeo;
    Location loc;
    Weather wx;
    bool ok;
    char error[48];
};
FetchJob job;
volatile bool busy = false, done = false;
uint32_t nextFetchMs = 0;
constexpr uint32_t REFRESH_MS = 3600UL * 1000;       // stündlich (auch für die aktuelle Außentemperatur)
constexpr uint32_t RETRY_MS = 30UL * 60 * 1000;      // nach Fehler in 30 Minuten
String lastError;

forecast::Result res;
float projPct[121];  // Prognose für die nächsten 120 Tage (für das Diagramm)
float storedK = 0;   // zuletzt gelernter Faktor (NVS)
uint32_t lastCalcMs = 0;
bool calcRequested = true;

// Mitternacht (Ortszeit) des Tages `offset` Tage nach `t`
time_t dayStart(time_t t, int offset, int *month = nullptr) {
    struct tm tm;
    localtime_r(&t, &tm);
    tm.tm_mday += offset;
    tm.tm_hour = 12;  // Mittag, damit Sommerzeitwechsel nicht stören
    tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    time_t noon = mktime(&tm);
    if (month) *month = tm.tm_mon;
    return noon - 12 * 3600;
}

// Gradtage eines Tages: Wetterdaten, wenn vorhanden, sonst Monatsprofil
float kdForDay(time_t now, int offset, bool *fromWeather = nullptr) {
    int month;
    time_t d = dayStart(now, offset, &month);
    if (wx.valid) {
        long idx = lround((double)(d - wx.day0) / 86400.0);
        if (idx >= 0 && idx < wx.count && !isnan(wx.temp[idx])) {
            if (fromWeather) *fromWeather = true;
            return kdFromTemp(wx.temp[idx]);
        }
    }
    if (fromWeather) *fromWeather = false;
    return profileKdPerDay(month);
}

// ---------- Einfacher JSON-Zugriff (die Antworten von Open-Meteo sind klein und fest aufgebaut) ----------
const char *after(const char *s, const char *key) {
    const char *p = s ? strstr(s, key) : nullptr;
    return p ? p + strlen(key) : nullptr;
}

// Liest ein Zahlen-Array wie [1.5,null,-2.0] ab p (zeigt hinter "[")
int parseArray(const char *p, float *out, int max) {
    int n = 0;
    while (p && *p && *p != ']' && n < max) {
        while (*p == ' ' || *p == ',') p++;
        if (strncmp(p, "null", 4) == 0) {
            out[n++] = NAN;
            p += 4;
        } else {
            char *end;
            float v = strtof(p, &end);
            if (end == p) break;
            out[n++] = v;
            p = end;
        }
    }
    return n;
}

bool httpGet(const String &url, String &body, char *error, size_t errLen) {
    // Verschlüsselt, aber ohne Zertifikatsprüfung: Es werden nur öffentliche Wetterdaten
    // abgerufen, im schlimmsten Fall wäre die Prognose falsch. Gesendet wird nur die PLZ.
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(10000);
    if (!http.begin(client, url)) {
        strlcpy(error, "Verbindung nicht möglich", errLen);
        return false;
    }
    int code = http.GET();
    if (code != 200) {
        snprintf(error, errLen, "Wetterdienst antwortet nicht (%d)", code);
        http.end();
        return false;
    }
    body = http.getString();
    http.end();
    return true;
}

// Prozent-Kodierung für einen Ortsnamen in der URL (Umlaute als UTF-8-Bytes)
String urlEncode(const char *in) {
    String out;
    for (const unsigned char *c = (const unsigned char *)in; *c; c++) {
        if (isalnum(*c) || *c == '-' || *c == '.' || *c == '_') {
            out += (char)*c;
        } else {
            char b[4];
            snprintf(b, sizeof(b), "%%%02X", *c);
            out += b;
        }
    }
    return out;
}

// Kopiert einen JSON-Text bis zum schließenden Anführungszeichen; Escape-Folgen (\") werden
// ausgelassen, damit der Text später gefahrlos in JSON und Anzeige landet
void copyJsonString(const char *src, char *dst, size_t len) {
    size_t n = 0;
    for (const char *c = src; c && *c && *c != '"' && n < len - 1; c++) {
        if (*c == '\\') {
            if (!*++c) break;
            continue;
        }
        dst[n++] = *c;
    }
    dst[n] = 0;
}

// Sucht in einer Open-Meteo-Geocoding-Antwort den ersten Treffer (bei `state` nur einen im
// passenden Bundesland) und übernimmt Koordinaten und Namen.
bool pickResult(const String &body, const char *state, FetchJob &j) {
    const char *p = after(body.c_str(), "\"results\":[");
    while (p && *p == '{') {
        const char *next = strstr(p + 1, "},{\"id\":");  // Beginn des nächsten Treffers
        String entry = next ? String(p).substring(0, next - p) : String(p);
        const char *e = entry.c_str();
        bool stateOk = !state || !state[0] || strstr(e, (String("\"admin1\":\"") + state + "\"").c_str());
        const char *lat = after(e, "\"latitude\":");
        const char *lon = after(e, "\"longitude\":");
        if (stateOk && lat && lon) {
            j.loc.lat = strtof(lat, nullptr);
            j.loc.lon = strtof(lon, nullptr);
            copyJsonString(after(e, "\"name\":\""), j.loc.name, sizeof(j.loc.name));
            return true;
        }
        p = next ? next + 2 : nullptr;
    }
    return false;
}

bool geocode(FetchJob &j) {
    String body;
    // 1. Versuch: Open-Meteo direkt mit der Postleitzahl
    String url = String("https://geocoding-api.open-meteo.com/v1/search?count=1&language=de&format=json&countryCode=DE&name=") + j.plz;
    if (!httpGet(url, body, j.error, sizeof(j.error))) return false;
    bool found = pickResult(body, nullptr, j);
    if (!found) {
        // 2. Versuch: Open-Meteo kennt viele deutsche PLZ nicht. Dann den Ortsnamen bei OpenPLZ
        // (amtliches Verzeichnis) nachschlagen und den Ort über seinen Namen suchen.
        if (!httpGet(String("https://openplzapi.org/de/Localities?postalCode=") + j.plz, body, j.error, sizeof(j.error)))
            return false;
        char name[48], state[40] = "";
        copyJsonString(after(body.c_str(), "\"name\":\""), name, sizeof(name));
        copyJsonString(after(after(body.c_str(), "\"federalState\":{"), "\"name\":\""), state, sizeof(state));
        if (name[0]) {
            url = String("https://geocoding-api.open-meteo.com/v1/search?count=10&language=de&format=json&countryCode=DE&name=") +
                  urlEncode(name);
            if (!httpGet(url, body, j.error, sizeof(j.error))) return false;
            // gleichnamige Orte: den im richtigen Bundesland nehmen, sonst den ersten
            found = pickResult(body, state, j) || pickResult(body, nullptr, j);
            if (found) strlcpy(j.loc.name, name, sizeof(j.loc.name));
        }
    }
    if (!found) {
        snprintf(j.error, sizeof(j.error), "PLZ %s nicht gefunden", j.plz);
        return false;
    }
    strlcpy(j.loc.plz, j.plz, sizeof(j.loc.plz));
    return true;
}

bool fetchWeather(FetchJob &j) {
    char url[256];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m&daily=temperature_2m_max,temperature_2m_min&past_days=%d&forecast_days=%d&timezone=Europe%%2FBerlin",
             j.loc.lat, j.loc.lon, WX_PAST, WX_FUTURE);
    String body;
    if (!httpGet(url, body, j.error, sizeof(j.error))) return false;
    const char *daily = after(body.c_str(), "\"daily\":{");
    const char *t0 = after(daily, "\"time\":[\"");
    const char *pmax = after(daily, "\"temperature_2m_max\":[");
    const char *pmin = after(daily, "\"temperature_2m_min\":[");
    int y, m, d;
    if (!t0 || !pmax || !pmin || sscanf(t0, "%d-%d-%d", &y, &m, &d) != 3) {
        strlcpy(j.error, "Wetterdaten unverständlich", sizeof(j.error));
        return false;
    }
    int n = min(parseArray(pmax, j.wx.tmax, WX_DAYS), parseArray(pmin, j.wx.tmin, WX_DAYS));
    for (int i = 0; i < n; i++) j.wx.temp[i] = (j.wx.tmax[i] + j.wx.tmin[i]) / 2;  // NAN bleibt NAN
    // "current_units" steht davor und enthält denselben Schlüssel, daher erst "current":{ suchen
    const char *cur = after(after(body.c_str(), "\"current\":{"), "\"temperature_2m\":");
    j.wx.current = cur && strncmp(cur, "null", 4) != 0 ? strtof(cur, nullptr) : NAN;
    struct tm tm = {};
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    j.wx.day0 = mktime(&tm) - 12 * 3600;
    j.wx.count = n;
    j.wx.valid = n > 0;
    j.wx.fetched = time(nullptr);
    return j.wx.valid;
}

void fetchTask(void *) {
    job.ok = (!job.needGeo || geocode(job)) && fetchWeather(job);
    done = true;
    busy = false;
    vTaskDelete(nullptr);
}

void startFetch() {
    const char *plz = settings::get().plz;
    memset(&job, 0, sizeof(job));
    strlcpy(job.plz, plz, sizeof(job.plz));
    job.needGeo = strcmp(loc.plz, plz) != 0 || loc.lat == 0;
    job.loc = loc;
    busy = true;
    nextFetchMs = millis() + RETRY_MS;  // wird bei Erfolg auf REFRESH_MS gesetzt
    // Eigener Task, damit die Oberfläche während der Abfrage (1–3 s) nicht stehen bleibt
    if (xTaskCreatePinnedToCore(fetchTask, "wetter", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
        busy = false;
        nextFetchMs = millis() + RETRY_MS;
    }
}

void saveLocation() {
    Preferences p;
    p.begin("fc", false);
    p.putString("plz", loc.plz);
    p.putFloat("lat", loc.lat);
    p.putFloat("lon", loc.lon);
    p.putString("name", loc.name);
    p.end();
}

// ---------- Rechnung ----------
void calculate() {
    forecast::Result r;
    const Reading &rd = level::current();
    time_t now = time(nullptr);
    if (!rd.valid || !net::timeSynced()) {
        res = r;
        return;
    }

    // 1. Faktor "Liter je Gradtag" aus dem Verlauf der letzten bis zu 60 Tage lernen
    float k = 0;
    size_t hc = storage::historyCount();
    if (hc >= 24) {
        float spanDays = (storage::historyAt(hc - 1).t - storage::historyAt(0).t) / 86400.0f;
        int days = (int)min(60.0f, spanDays);
        if (days >= 7) {
            // Gradtage passend zum Verbrauchsfenster "letzte days*24 Stunden": heute nur der
            // vergangene Teil, dafür der Rest des Tages vor dem Fenster anteilig
            float today = (now - dayStart(now, 0)) / 86400.0f;
            float kd = today * kdForDay(now, 0) + (1 - today) * kdForDay(now, -days);
            for (int i = 1; i < days; i++) kd += kdForDay(now, -i);
            float liters = storage::consumptionLiters(days * 24);
            if (kd >= 40) {  // genug Heiztage für eine belastbare Aussage
                k = liters / kd;
                if (fabsf(k - storedK) > 0.01f) {
                    storedK = k;
                    Preferences p;
                    p.begin("fc", false);
                    p.putFloat("k", k);
                    p.end();
                }
            }
        }
    }
    if (k <= 0) k = storedK;  // z. B. im Sommer: Wert aus der letzten Heizperiode
    if (k <= 0) {
        res = r;
        return;
    }

    // 2. Tag für Tag vorausrechnen
    const Settings &s = settings::get();
    float liters = rd.liters;
    float warnL = s.capacityL * s.warnPct / 100, critL = s.capacityL * s.critPct / 100;
    r.warnReached = liters < warnL;
    r.critReached = liters < critL;
    bool anyWeather = false;
    projPct[0] = rd.pct;
    for (int d = 1; d <= forecast::MAX_DAYS; d++) {
        bool w = false;
        liters -= k * kdForDay(now, d, &w);
        anyWeather |= w;
        if (liters < 0) liters = 0;
        if (d <= 120) projPct[d] = liters / s.capacityL * 100;
        if (r.daysToWarn < 0 && !r.warnReached && liters < warnL) r.daysToWarn = d;
        if (r.daysToCrit < 0 && !r.critReached && liters < critL) r.daysToCrit = d;
        if (liters <= 0) {
            r.daysToEmpty = d;
            for (int i = d + 1; i <= 120; i++) projPct[i] = 0;
            break;
        }
    }
    r.valid = true;
    r.litersPerKd = k;
    r.source = anyWeather ? forecast::Source::Weather : forecast::Source::Profile;
    res = r;
}
}  // namespace

namespace forecast {
void begin() {
    Preferences p;
    p.begin("fc", false);  // schreibbar öffnen: legt den Namensraum beim ersten Start an
    // isKey: beim ersten Start gibt es die Werte noch nicht (sonst Fehlermeldungen im Log)
    if (p.isKey("k")) storedK = p.getFloat("k", 0);
    if (p.isKey("plz")) {
        p.getString("plz", loc.plz, sizeof(loc.plz));
        loc.lat = p.getFloat("lat", 0);
        loc.lon = p.getFloat("lon", 0);
        p.getString("name", loc.name, sizeof(loc.name));
    }
    p.end();
}

void locationChanged() {
    wx.valid = false;
    lastError = "";
    nextFetchMs = millis();
    calcRequested = true;
}

void requestRecalc() { calcRequested = true; }

void loop() {
    uint32_t now = millis();
    if (done) {  // Ergebnis des Hintergrund-Tasks übernehmen
        done = false;
        if (job.ok && strcmp(job.plz, settings::get().plz) == 0) {
            if (job.needGeo) {
                loc = job.loc;
                saveLocation();
            }
            wx = job.wx;
            lastError = "";
            nextFetchMs = now + REFRESH_MS;
            Serial.printf("[PROGNOSE] Wetterdaten für %s %s geladen (%d Tage)\n", loc.plz, loc.name, wx.count);
        } else {
            lastError = job.ok ? "" : job.error;
            nextFetchMs = now + (job.ok ? 0 : RETRY_MS);
            if (!job.ok) Serial.printf("[PROGNOSE] %s\n", job.error);
        }
        calcRequested = true;
    }
    bool wantWeather = settings::get().plz[0] && net::connected() && net::timeSynced();
    if (wantWeather && !busy && !done && (int32_t)(now - nextFetchMs) >= 0) startFetch();

    if (calcRequested || now - lastCalcMs > 3600000UL || (!res.valid && now - lastCalcMs > 60000)) {
        calcRequested = false;
        lastCalcMs = now;
        calculate();
    }
}

const Result &current() { return res; }

const char *sourceText() {
    static char buf[64];
    if (!res.valid) return "keine Prognose";
    if (res.source == Source::Weather) {
        snprintf(buf, sizeof(buf), "Wetterdaten %s", loc.name[0] ? loc.name : loc.plz);
        return buf;
    }
    return "Monatsprofil";
}

String statusText() {
    const Settings &s = settings::get();
    String t;
    if (!s.plz[0]) t = "Standort: keine PLZ, Prognose nach Monatsprofil";
    else if (strcmp(loc.plz, s.plz) == 0 && loc.name[0]) t = String("Standort: ") + s.plz + " " + loc.name;
    else t = String("Standort: PLZ ") + s.plz + " (wird gesucht)";
    if (wx.valid && wx.fetched) {
        struct tm tm;
        localtime_r(&wx.fetched, &tm);
        char b[40];
        strftime(b, sizeof(b), "\nWetterdaten vom %d.%m. %H:%M", &tm);
        t += b;
    } else if (lastError.length()) {
        t += "\n" + lastError + ", nutze Monatsprofil";
    }
    if (res.valid) {
        char b[48];
        snprintf(b, sizeof(b), "\nVerbrauch je Gradtag: %.2f l", res.litersPerKd);
        t += b;
    } else {
        t += "\nPrognose: noch zu wenig Verlaufsdaten (mind. 7 Tage)";
    }
    return t;
}

bool weatherNow(float &current, float &todayMin, float &todayMax) {
    if (!wx.valid) return false;
    time_t now = time(nullptr);
    long idx = lround((double)(dayStart(now, 0) - wx.day0) / 86400.0);
    if (idx < 0 || idx >= wx.count) return false;
    current = wx.current;
    todayMin = wx.tmin[idx];
    todayMax = wx.tmax[idx];
    return !isnan(current) || !isnan(todayMin);
}

float projectedPct(int day) {
    if (!res.valid || day < 0 || day > 120) return -1;
    return projPct[day];
}
}  // namespace forecast
