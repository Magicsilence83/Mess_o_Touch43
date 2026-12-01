#include "storage.h"
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#include <driver/sdspi_host.h>
#include <driver/spi_common.h>
#include <esp_heap_caps.h>
#include <sys/stat.h>
#include "../board/board.h"
#include "level.h"

namespace {
constexpr size_t HISTORY_MAX = 24 * 90;  // 90 Tage Stundenwerte
constexpr const char *MEAS_FILE = SD_MOUNT_POINT "/measurements.csv";
constexpr const char *CONF_FILE = SD_MOUNT_POINT "/config.csv";

sdmmc_card_t *card = nullptr;
bool mounted = false;
Sample *hist = nullptr;
size_t histHead = 0, histCount = 0;  // Ringpuffer

void pushSample(const Sample &s) {
    if (!hist) return;
    hist[(histHead + histCount) % HISTORY_MAX] = s;
    if (histCount < HISTORY_MAX) histCount++;
    else histHead = (histHead + 1) % HISTORY_MAX;
}

bool timeValid(struct tm &tm) {
    time_t now = time(nullptr);
    localtime_r(&now, &tm);
    return tm.tm_year + 1900 >= 2024;
}

// Lädt die letzten Einträge aus measurements.csv (Format von V5/V6:
// "Datum,Messwert,Prozentwert,Restmenge", Datum "YYYY-MM-DD HH:MM")
void loadHistory() {
    FILE *f = fopen(MEAS_FILE, "r");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    long start = size - (long)HISTORY_MAX * 48;  // ~40 Byte pro Zeile
    if (start > 0) {
        fseek(f, start, SEEK_SET);
        char skip[128];
        fgets(skip, sizeof(skip), f);  // angebrochene Zeile verwerfen
    } else {
        fseek(f, 0, SEEK_SET);
    }
    char line[128];
    size_t n = 0;
    while (fgets(line, sizeof(line), f)) {
        struct tm tm = {};
        float mm, pct, liters;
        int y, mo, d, h, mi;
        if (sscanf(line, "%d-%d-%d %d:%d,%f,%f,%f", &y, &mo, &d, &h, &mi, &mm, &pct, &liters) != 8) continue;
        if (y < 2000) continue;  // V5 hat ohne NTP mit 1970 protokolliert
        tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d;
        tm.tm_hour = h; tm.tm_min = mi; tm.tm_isdst = -1;
        pushSample({mktime(&tm), mm, pct, liters});
        n++;
    }
    fclose(f);
    Serial.printf("[SD] %u Verlaufswerte geladen\n", (unsigned)n);
}

void appendMeasurement(const struct tm &tm, const Reading &r) {
    if (!mounted) return;
    struct stat st;
    bool exists = stat(MEAS_FILE, &st) == 0;
    FILE *f = fopen(MEAS_FILE, "a");
    if (!f) {
        Serial.println("[SD] measurements.csv kann nicht geöffnet werden");
        return;
    }
    if (!exists) fputs("Datum,Messwert,Prozentwert,Restmenge\n", f);
    char ts[20];
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M", &tm);
    fprintf(f, "%s,%u,%.1f,%.0f\n", ts, r.distance, r.pct, r.liters);
    fclose(f);
}
}  // namespace

namespace storage {
bool begin() {
    hist = (Sample *)heap_caps_malloc(sizeof(Sample) * HISTORY_MAX, MALLOC_CAP_SPIRAM);

    spi_bus_config_t bus = {};
    bus.mosi_io_num = PIN_SD_MOSI;
    bus.miso_io_num = PIN_SD_MISO;
    bus.sclk_io_num = PIN_SD_CLK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = 4000;
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    if (spi_bus_initialize((spi_host_device_t)host.slot, &bus, SDSPI_DEFAULT_DMA) != ESP_OK) {
        Serial.println("[SD] SPI-Bus-Fehler");
        return false;
    }
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.gpio_cs = GPIO_NUM_NC;  // CS liegt über den CH422G (EXIO4) dauerhaft auf low
    slot.host_id = (spi_host_device_t)host.slot;
    esp_vfs_fat_sdmmc_mount_config_t mcfg = {};
    mcfg.format_if_mount_failed = false;
    mcfg.max_files = 4;
    mcfg.allocation_unit_size = 16 * 1024;
    esp_err_t err = esp_vfs_fat_sdspi_mount(SD_MOUNT_POINT, &host, &slot, &mcfg, &card);
    mounted = err == ESP_OK;
    if (!mounted) {
        Serial.printf("[SD] Keine SD-Karte (%s)\n", esp_err_to_name(err));
        return false;
    }
    Serial.printf("[SD] SD-Karte bereit, %llu MB\n", ((uint64_t)card->csd.capacity) * card->csd.sector_size / (1024 * 1024));
    loadHistory();
    return true;
}

bool sdOk() { return mounted; }

uint64_t sdFreeBytes() {
    if (!mounted) return 0;
    uint64_t total = 0, freeB = 0;
    if (esp_vfs_fat_info(SD_MOUNT_POINT, &total, &freeB) != ESP_OK) return 0;
    return freeB;
}

bool readConfigLine(char *buf, size_t len) {
    if (!mounted) return false;
    FILE *f = fopen(CONF_FILE, "r");
    if (!f) return false;
    bool ok = fgets(buf, len, f) != nullptr;
    fclose(f);
    return ok;
}

void writeConfigLine(const char *line) {
    if (!mounted) return;
    FILE *f = fopen(CONF_FILE, "w");  // "w" überschreibt die Datei
    if (!f) return;
    fputs(line, f);
    fclose(f);
}

// Ein Eintrag pro Stunde, zur vollen Stunde. Fehlt nach einem Neustart der Eintrag der
// laufenden Stunde, wird er sofort nachgeholt (wie V6: erster Eintrag, sobald die Uhrzeit da ist).
void loop() {
    struct tm tm;
    if (!timeValid(tm)) return;          // keine Einträge mit "1970"
    time_t now = time(nullptr);
    long slot = (long)(now / 3600);      // Stundenraster (Zeitzonen liegen auf vollen Stunden)
    static long lastSlot = -1;
    if (lastSlot < 0 && histCount > 0) lastSlot = (long)(historyAt(histCount - 1).t / 3600);
    if (slot <= lastSlot) return;
    const Reading &r = level::current();
    if (!r.valid) return;                // Sensorfehler werden nicht gespeichert
    appendMeasurement(tm, r);
    pushSample({now, (float)r.distance, r.pct, r.liters});
    lastSlot = slot;
}

size_t historyCount() { return histCount; }
const Sample &historyAt(size_t i) { return hist[(histHead + i) % HISTORY_MAX]; }

float consumptionLiters(uint32_t hours) {
    if (histCount < 2) return 0;
    time_t from = time(nullptr) - (time_t)hours * 3600;
    float sum = 0;
    for (size_t i = 1; i < histCount; i++) {
        const Sample &a = historyAt(i - 1), &b = historyAt(i);
        if (b.t < from) continue;
        float d = a.liters - b.liters;
        if (d > 0 && d < 200) sum += d;  // Sprünge > 200 l/h sind Ausreißer oder Nachfüllung
    }
    return sum;
}

float avgPerDay(uint32_t days) {
    if (histCount < 24) return -1;
    time_t span = historyAt(histCount - 1).t - historyAt(0).t;
    float coveredDays = min<float>(days, span / 86400.0f);
    if (coveredDays < 1) return -1;
    return consumptionLiters(days * 24) / coveredDays;
}

bool streamFile(const char *name, ChunkFn fn, void *ctx) {
    if (!mounted) return false;
    char path[64];
    snprintf(path, sizeof(path), SD_MOUNT_POINT "/%s", name);
    FILE *f = fopen(path, "r");
    if (!f) return false;
    static char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) fn(buf, n, ctx);
    fclose(f);
    return true;
}
}  // namespace storage
