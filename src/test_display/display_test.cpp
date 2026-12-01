// Display-Test (nur Env "displaytest"): prüft PSRAM, IO-Expander, RGB-Panel und Touch
// ohne den Rest der Anwendung. Zeigt Farbbalken und einen Punkt, wo der Finger liegt,
// und meldet jede Sekunde "lebt" auf der seriellen Schnittstelle (UART-Buchse, 115200 Baud).
#ifdef DISPLAY_TEST
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include "../board/board.h"
#include "../board/ch422g.h"
#include "../board/display.h"

// Stub: in der Anwendung entscheidet power.cpp, ob eine Berührung weitergegeben wird
namespace power {
bool filterTouch(bool pressed) { return pressed; }
}

static lv_obj_t *dot;

static void touchEvent(lv_event_t *e) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);
    lv_obj_set_pos(dot, p.x - 15, p.y - 15);
    Serial.printf("[TEST] Touch bei %d/%d\n", p.x, p.y);
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[TEST] Display-Test startet");
    Serial.printf("[TEST] PSRAM: %u kB gesamt, %u kB frei\n", (unsigned)(ESP.getPsramSize() / 1024),
                  (unsigned)(ESP.getFreePsram() / 1024));
    Serial.printf("[TEST] intern frei: %u kB, größter DMA-Block: %u kB\n", (unsigned)(ESP.getFreeHeap() / 1024),
                  (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) / 1024));

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
    Serial.println(ch422g::begin() ? "[TEST] CH422G ok (Beleuchtung an)" : "[TEST] CH422G antwortet NICHT");

    if (!display::begin()) {
        Serial.println("[TEST] display::begin() FEHLGESCHLAGEN");
        return;
    }
    Serial.println("[TEST] Display initialisiert");

    const uint32_t colors[] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff, 0x000000, 0xffff00, 0x00ffff, 0xff00ff};
    lv_obj_t *scr = lv_scr_act();
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 8; i++) {
        lv_obj_t *bar = lv_obj_create(scr);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, LCD_H_RES / 8, LCD_V_RES);
        lv_obj_set_pos(bar, i * LCD_H_RES / 8, 0);
        lv_obj_set_style_bg_color(bar, lv_color_hex(colors[i]), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    }
    dot = lv_obj_create(scr);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 30, 30);
    lv_obj_set_style_radius(dot, 15, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(0x808080), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_center(dot);
    lv_obj_add_event_cb(scr, touchEvent, LV_EVENT_PRESSING, nullptr);
    Serial.println("[TEST] Farbbalken gezeichnet");
}

void loop() {
    static uint32_t last = 0;
    display::loop();
    if (millis() - last > 1000) {
        last = millis();
        Serial.printf("[TEST] lebt, %lu s\n", (unsigned long)(millis() / 1000));
    }
    delay(5);
}
#endif
