#include "power.h"
#include "../board/ch422g.h"
#include "../ui/ui.h"
#include "level.h"
#include "settings.h"

namespace {
power::Mode m = power::Mode::Active;
uint32_t lastActivity = 0;
bool swallowing = false;      // Finger liegt noch vom Aufwecken auf
uint32_t lastToggle = 0;
bool blinkOn = false;
uint32_t testUntil = 0;
LevelState testState = LevelState::Critical;

// Umschaltzeiten. V6-LED: 100 ms (kritisch) bzw. 500 ms (Warnung).
// Für ein großes, helles Display ist 100 ms (5 Hz) unangenehm, daher 250 ms.
constexpr uint32_t BLINK_CRIT_MS = 250;
constexpr uint32_t BLINK_WARN_MS = 500;

void enterIdle() {
    m = power::Mode::Idle;
    ui::showIdle(true);
    blinkOn = false;
    ch422g::setBacklight(false);
    lastToggle = millis();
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
    ui::showIdle(false);
    ch422g::setBacklight(true);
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
    uint32_t period = 0;
    if (s.blinkInIdle || testing) {
        if (st == LevelState::Critical) period = BLINK_CRIT_MS;
        else if (st == LevelState::Warn) period = BLINK_WARN_MS;
    }
    if (period == 0) {
        if (blinkOn) { blinkOn = false; ch422g::setBacklight(false); }
        return;
    }
    if (now - lastToggle >= period) {
        lastToggle = now;
        blinkOn = !blinkOn;
        ch422g::setBacklight(blinkOn);
    }
}
}  // namespace power
