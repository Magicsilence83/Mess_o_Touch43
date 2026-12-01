#include "sysinfo.h"
#include <Preferences.h>
#include <esp_app_desc.h>
#include <esp_system.h>
#include "settings.h"
#if __has_include("version_info.h")
#include "version_info.h"  // beim Build erzeugt (tools/version.py)
#else
#define GIT_REV "unbekannt"
#define BUILD_DATE __DATE__
#endif

namespace {
esp_reset_reason_t reason = ESP_RST_UNKNOWN;
uint32_t boots = 0, crashes = 0;

bool isCrash(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        case ESP_RST_BROWNOUT:
        case ESP_RST_PWR_GLITCH:
        case ESP_RST_CPU_LOCKUP:
            return true;
        default:
            return false;
    }
}
}  // namespace

namespace sysinfo {
void begin() {
    reason = esp_reset_reason();
    // Zähler gelten je Firmware: Nach einem Update (anderer Prüfsumme) beginnen sie bei null
    char sha[17];
    esp_app_get_elf_sha256(sha, sizeof(sha));
    Preferences p;
    p.begin("sys", false);
    if (p.getString("fw", "") != sha) {
        p.putString("fw", sha);
        p.putUInt("boots", 0);
        p.putUInt("crashes", 0);
    }
    boots = p.getUInt("boots", 0) + 1;
    crashes = p.getUInt("crashes", 0) + (isCrash(reason) ? 1 : 0);
    p.putUInt("boots", boots);
    if (isCrash(reason)) p.putUInt("crashes", crashes);
    p.end();
    Serial.printf("[SYS] Version %s\n", versionText().c_str());
    Serial.printf("[SYS] Neustart-Grund: %s, Start %lu seit Update, davon %lu Abstürze\n", resetReason(),
                  (unsigned long)boots, (unsigned long)crashes);
}

const char *resetReason() {
    switch (reason) {
        case ESP_RST_POWERON: return "Einschalten/Reset-Taste";
        case ESP_RST_EXT: return "Reset-Taste";
        case ESP_RST_SW: return "Neustart (Update/Software)";
        case ESP_RST_PANIC: return "Absturz";
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: return "Watchdog (Programm hing)";
        case ESP_RST_BROWNOUT: return "Unterspannung";
        case ESP_RST_PWR_GLITCH: return "Spannungseinbruch";
        case ESP_RST_CPU_LOCKUP: return "Prozessor blockiert";
        case ESP_RST_DEEPSLEEP: return "Aufwachen";
        case ESP_RST_USB: return "USB";
        case ESP_RST_JTAG: return "JTAG";
        default: return "unbekannt";
    }
}

bool lastWasCrash() { return isCrash(reason); }
uint32_t bootCount() { return boots; }
uint32_t crashCount() { return crashes; }
const char *gitRev() { return GIT_REV; }
const char *buildDate() { return BUILD_DATE; }
String versionText() { return String(FW_VERSION " (") + GIT_REV + ", " + BUILD_DATE + ")"; }
}  // namespace sysinfo
