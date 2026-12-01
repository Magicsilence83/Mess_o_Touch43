#include "power.h"
#include "../ui/ui.h"
#include "level.h"
#include "settings.h"

namespace {
power::Mode m = power::Mode::Active;
uint32_t lastActivity = 0;
bool swallowing = false;      // Finger liegt noch vom Aufwecken auf
uint32_t testUntil = 0;

// Die Hintergrundbeleuchtung wird nach dem Start NIE mehr geschaltet: Jedes Einschalten zieht
// so viel Strom, dass die Versorgung auf dem Board einbricht (Absturz des ESP32, USB-Wandler und
// TOF10120 steigen aus). "Dunkel" heißt daher: schwarzer Bildschirm bei eingeschaltetem Licht.
// Bei Warnung, kritischem Stand oder Sensorfehler zeigt der Ruhemodus statt Schwarz dauerhaft
// (ohne Blinken) die rote Meldung mit Restprozent und geschätzten Tagen.
bool showWarning(LevelState st) {
    return st == LevelState::Warn || st == LevelState::Critical || st == LevelState::SensorError;
}

void enterIdle() {
    m = power::Mode::Idle;
    ui::showIdle(true);
    ui::setBlank(true);
}
}  // namespace

namespace power {
void begin() { lastActivity = millis(); }

bool filterTouch(bool pressed) {
    if (pressed) {
        if (m == Mode::Idle) {
            wake();
            swallowing = true;
        }
        lastActivity = millis();
    } else {
        swallowing = false;
    }
    return pressed && !swallowing;
}

void wake() {
    m = Mode::Active;
    testUntil = 0;
    lastActivity = millis();
    ui::setBlank(false);
    ui::showIdle(false);
}

void sleepNow() { enterIdle(); }

void warningPreview(uint32_t ms) {
    testUntil = millis() + ms;
    enterIdle();
}

Mode mode() { return m; }

void loop() {
    uint32_t now = millis();
    Settings &s = settings::get();
    if (m == Mode::Active) {
        if (s.idleTimeoutS > 0 && now - lastActivity > (uint32_t)s.idleTimeoutS * 1000) enterIdle();
        return;
    }
    bool testing = testUntil && (int32_t)(testUntil - now) > 0;
    if (testUntil && !testing) {  // Vorschau vorbei -> zurück
        wake();
        return;
    }
    ui::setBlank(!(testing || (s.blinkInIdle && showWarning(level::state()))));
}
}  // namespace power
