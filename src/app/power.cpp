#include "power.h"
#include "../ui/ui.h"
#include "level.h"
#include "settings.h"

namespace {
power::Mode m = power::Mode::Active;
uint32_t lastActivity = 0;
bool swallowing = false;      // Finger liegt noch vom Aufwecken auf
uint32_t lastToggle = 0;
bool blinkOn = false;
uint8_t step = 0;             // Position im Blinkmuster
const uint16_t *activePattern = nullptr;
uint32_t testUntil = 0;
LevelState testState = LevelState::Critical;

// Die Hintergrundbeleuchtung wird nach dem Start NIE mehr geschaltet: Jedes Einschalten zieht
// so viel Strom, dass die Versorgung auf dem Board einbricht (Absturz des ESP32, USB-Wandler und
// TOF10120 steigen aus). "Dunkel" heißt daher: schwarzer Bildschirm bei eingeschaltetem Licht.
//
// Blinkmuster: abwechselnd Dauer "an", Dauer "aus" in ms, 0 beendet das Muster.
// V6-LED: 100 ms (kritisch) bzw. 500 ms (Warnung). Für ein großes, helles Display ist
// 100 ms (5 Hz) unangenehm, daher 250 ms. Sensorfehler: Doppelblitz alle 2 s.
constexpr uint16_t BLINK_CRIT[] = {250, 250, 0};
constexpr uint16_t BLINK_WARN[] = {500, 500, 0};
constexpr uint16_t BLINK_SENSOR[] = {150, 150, 150, 1550, 0};

const uint16_t *patternFor(LevelState st) {
    switch (st) {
        case LevelState::Critical: return BLINK_CRIT;
        case LevelState::Warn: return BLINK_WARN;
        case LevelState::SensorError: return BLINK_SENSOR;
        default: return nullptr;
    }
}

void enterIdle() {
    m = power::Mode::Idle;
    ui::showIdle(true);
    blinkOn = false;
    activePattern = nullptr;  // Blinkmuster beginnt von vorn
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

void blinkTest(uint32_t ms) {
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
    if (testUntil && !testing) {  // Blinktest vorbei -> zurück
        wake();
        return;
    }
    LevelState st = testing ? testState : level::state();
    const uint16_t *pattern = (s.blinkInIdle || testing) ? patternFor(st) : nullptr;
    if (pattern != activePattern) {  // Zustand hat sich geändert: Muster von vorn, dunkel beginnen
        activePattern = pattern;
        step = 1;
        lastToggle = now;
        if (blinkOn) { blinkOn = false; ui::setBlank(true); }
    }
    if (!pattern) return;
    // gerader Index = Phase "an", ungerader = Phase "aus"; begonnen wird mit der ersten Pause
    if (now - lastToggle < pattern[step]) return;
    lastToggle = now;
    step++;
    if (pattern[step] == 0) step = 0;
    blinkOn = (step % 2) == 0;
    ui::setBlank(!blinkOn);
}
}  // namespace power
