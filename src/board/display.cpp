#include "display.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include "board.h"
#include "touch_gt911.h"
#include "../app/power.h"

namespace {
esp_lcd_panel_handle_t panel = nullptr;
lv_disp_draw_buf_t drawBuf;
lv_disp_drv_t dispDrv;
lv_indev_drv_t indevDrv;
constexpr int DRAW_BUF_LINES = 40;
constexpr uint32_t RESYNC_MS = 500;  // spätestens nach 0,5 s ist ein Bildversatz wieder weg

void flushCb(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *px) {
    esp_lcd_panel_draw_bitmap(panel, a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
    lv_disp_flush_ready(drv);
}

void touchCb(lv_indev_drv_t *, lv_indev_data_t *data) {
    uint16_t x = 0, y = 0;
    bool pressed = gt911::read(x, y);
    // Der Ruhemodus entscheidet, ob die Berührung an die Oberfläche geht
    // (der erste Tipp weckt nur das Display und löst nichts aus).
    pressed = power::filterTouch(pressed);
    data->point.x = x;
    data->point.y = y;
    data->state = pressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
}  // namespace

namespace display {
bool begin() {
    esp_lcd_rgb_panel_config_t cfg = {};
    cfg.data_width = 16;
    cfg.bits_per_pixel = 16;
    cfg.num_fbs = 1;
    // Kein Bounce-Buffer: Dessen Interrupt kopiert Pixel aus dem PSRAM. Während eines
    // Flash-Schreibvorgangs (NVS, Einstellungen speichern) ist der Cache und damit das PSRAM
    // abgeschaltet, und der vorkompilierte Arduino-Core ist dafür nicht ausgelegt
    // (CONFIG_LCD_RGB_ISR_IRAM_SAFE fehlt) -> Absturz "Cache disabled but cached memory region
    // accessed" und Boot-Schleife. Ohne Bounce-Buffer liest der DMA direkt aus dem PSRAM;
    // beim Schreiben in den Flash kann das Bild höchstens kurz zucken.
    cfg.bounce_buffer_size_px = 0;
    cfg.dma_burst_size = 64;
    cfg.clk_src = LCD_CLK_SRC_DEFAULT;
    cfg.disp_gpio_num = -1;
    cfg.pclk_gpio_num = PIN_LCD_PCLK;
    cfg.vsync_gpio_num = PIN_LCD_VSYNC;
    cfg.hsync_gpio_num = PIN_LCD_HSYNC;
    cfg.de_gpio_num = PIN_LCD_DE;
    const int dataPins[16] = PIN_LCD_DATA;
    for (int i = 0; i < 16; i++) cfg.data_gpio_nums[i] = dataPins[i];
    cfg.timings.pclk_hz = LCD_PCLK_HZ;
    cfg.timings.h_res = LCD_H_RES;
    cfg.timings.v_res = LCD_V_RES;
    cfg.timings.hsync_back_porch = LCD_HSYNC_BP;
    cfg.timings.hsync_front_porch = LCD_HSYNC_FP;
    cfg.timings.hsync_pulse_width = LCD_HSYNC_PW;
    cfg.timings.vsync_back_porch = LCD_VSYNC_BP;
    cfg.timings.vsync_front_porch = LCD_VSYNC_FP;
    cfg.timings.vsync_pulse_width = LCD_VSYNC_PW;
    cfg.timings.flags.pclk_active_neg = true;
    cfg.flags.fb_in_psram = true;

    if (esp_lcd_new_rgb_panel(&cfg, &panel) != ESP_OK) {
        Serial.println("[LCD] RGB-Panel konnte nicht initialisiert werden");
        return false;
    }
    esp_lcd_panel_reset(panel);
    esp_lcd_panel_init(panel);

    lv_init();
    size_t bufPx = LCD_H_RES * DRAW_BUF_LINES;
    auto *buf1 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    auto *buf2 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!buf1) {
        Serial.println("[LCD] Kein Speicher für LVGL-Puffer");
        return false;
    }
    lv_disp_draw_buf_init(&drawBuf, buf1, buf2, bufPx);

    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = LCD_H_RES;
    dispDrv.ver_res = LCD_V_RES;
    dispDrv.flush_cb = flushCb;
    dispDrv.draw_buf = &drawBuf;
    lv_disp_drv_register(&dispDrv);

    if (!gt911::begin()) Serial.println("[TOUCH] GT911 nicht gefunden");
    else Serial.printf("[TOUCH] GT911 an 0x%02X\n", gt911::address());

    lv_indev_drv_init(&indevDrv);
    indevDrv.type = LV_INDEV_TYPE_POINTER;
    indevDrv.read_cb = touchCb;
    lv_indev_drv_register(&indevDrv);
    return true;
}

void loop() {
    lv_timer_handler();
    // Ohne Bounce-Buffer kann der DMA bei hoher PSRAM-Last (WLAN, Neuzeichnen, Flash schreiben)
    // kurz zu spät kommen; das Bild verrutscht dann dauerhaft um einige Pixel. Ein Neustart der
    // Übertragung (wird erst beim nächsten VSYNC ausgeführt) richtet es wieder aus.
    // Empfehlung von Espressif für diesen Fall: esp_lcd_rgb_panel_restart().
    static uint32_t lastResync = 0;
    if (panel && millis() - lastResync >= RESYNC_MS) {
        lastResync = millis();
        esp_lcd_rgb_panel_restart(panel);
    }
}
}  // namespace display
