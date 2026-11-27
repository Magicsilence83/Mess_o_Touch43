// Touch-Oberfläche: Statusleiste, Übersicht mit Tank, Verlauf, Einstellungen, Ruhebildschirm.
#include "ui.h"
#include <Arduino.h>
#include <time.h>
#include "../app/level.h"
#include "../app/net.h"
#include "../app/power.h"
#include "../app/settings.h"
#include "../app/storage.h"
#include "../board/board.h"

namespace {
// ---------- Farben ----------
const lv_color_t C_BG = lv_color_hex(0x10131a);
const lv_color_t C_CARD = lv_color_hex(0x1b2030);
const lv_color_t C_MUTED = lv_color_hex(0x8b93a7);
const lv_color_t C_TEXT = lv_color_hex(0xe8eaef);
const lv_color_t C_OIL = lv_color_hex(0xc0702a);
const lv_color_t C_OK = lv_color_hex(0x3aa357);
const lv_color_t C_WARN = lv_color_hex(0xe8a317);
const lv_color_t C_CRIT = lv_color_hex(0xe04848);

constexpr int STATUS_H = 44;
constexpr int TAB_H = 64;

// ---------- Objekte ----------
lv_obj_t *scrMain, *scrIdle;
lv_obj_t *lblClock, *lblWifi, *lblSd, *lblSensor;
lv_obj_t *tankBar, *tankWarnLine, *lblPct, *lblLiters, *lblOf, *chip, *chipLbl, *lblInfo;
lv_obj_t *chart, *rangeBtns, *lblChartInfo;
lv_chart_series_t *ser;
lv_obj_t *idlePct, *idleState, *idleClock;
lv_obj_t *kb;
lv_obj_t *settingsTab;
lv_obj_t *taTank, *taFull, *taEmpty, *slWarn, *slCrit, *slIdle, *lblWarn, *lblCrit, *lblIdle, *swBlink;
lv_obj_t *wifiList, *lblSysInfo;
lv_obj_t *wifiModal = nullptr, *scanList, *taSsid, *taPass, *lblScan;

constexpr int CHART_POINTS = 240;
lv_coord_t chartData[CHART_POINTS];
const uint32_t RANGE_HOURS[] = {24, 24 * 7, 24 * 30, 24 * 90};
int rangeIdx = 1;

// ---------- Hilfen ----------
String fmtNum(float v, int decimals) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%.*f", decimals, v);
    String s(buf);
    int dot = s.indexOf('.');
    String intPart = dot >= 0 ? s.substring(0, dot) : s;
    String frac = dot >= 0 ? s.substring(dot + 1) : "";
    bool neg = intPart.startsWith("-");
    if (neg) intPart = intPart.substring(1);
    String grouped;
    for (int i = 0; i < (int)intPart.length(); i++) {
        if (i > 0 && (intPart.length() - i) % 3 == 0) grouped += '.';
        grouped += intPart[i];
    }
    return (neg ? "-" : "") + grouped + (decimals > 0 ? "," + frac : "");
}

lv_color_t stateColor(LevelState st) {
    switch (st) {
        case LevelState::Ok: return C_OK;
        case LevelState::Warn: return C_WARN;
        case LevelState::Critical: return C_CRIT;
        default: return C_MUTED;
    }
}

lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text = "") {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t *card(lv_obj_t *parent, const char *title) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_width(c, lv_pct(100));
    lv_obj_set_height(c, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(c, C_CARD, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_radius(c, 14, 0);
    lv_obj_set_style_pad_all(c, 16, 0);
    lv_obj_set_style_pad_row(c, 12, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    label(c, &font_de_28, C_TEXT, title);
    return c;
}

lv_obj_t *row(lv_obj_t *parent) {
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 12, 0);
    return r;
}

lv_obj_t *button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, lv_color_t color = lv_color_hex(0x2f3a55)) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_style_bg_color(b, color, 0);
    lv_obj_set_style_pad_hor(b, 18, 0);
    lv_obj_set_style_pad_ver(b, 12, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *l = label(b, &font_de_20, C_TEXT, text);
    lv_obj_center(l);
    return b;
}

// ---------- Bildschirmtastatur ----------
void kbHide() {
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(kb, nullptr);
    lv_obj_set_style_pad_bottom(settingsTab, 16, 0);
}

void kbEvent(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) kbHide();
}

void taEvent(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_FOCUSED || code == LV_EVENT_CLICKED) {
        bool numeric = lv_obj_get_user_data(ta) != nullptr;
        lv_keyboard_set_mode(kb, numeric ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
        lv_keyboard_set_textarea(kb, ta);
        lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(kb);
        if (lv_obj_get_screen(ta) == scrMain && !wifiModal) {
            lv_obj_set_style_pad_bottom(settingsTab, 260, 0);
            lv_obj_scroll_to_view_recursive(ta, LV_ANIM_ON);
        }
    } else if (code == LV_EVENT_DEFOCUSED) {
        kbHide();
    }
}

lv_obj_t *textarea(lv_obj_t *parent, bool numeric, int width) {
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_obj_set_width(ta, width);
    lv_obj_set_style_text_font(ta, &font_de_20, 0);
    if (numeric) {
        lv_textarea_set_accepted_chars(ta, "0123456789");
        lv_textarea_set_max_length(ta, 5);
        lv_obj_set_user_data(ta, (void *)1);
    }
    lv_obj_add_event_cb(ta, taEvent, LV_EVENT_ALL, nullptr);
    return ta;
}

lv_obj_t *labeledField(lv_obj_t *parent, const char *text, bool numeric) {
    lv_obj_t *r = row(parent);
    label(r, &font_de_20, C_TEXT, text);
    return textarea(r, numeric, 160);
}

// ---------- Statusleiste ----------
void buildStatusBar(lv_obj_t *scr) {
    lv_obj_t *bar = lv_obj_create(scr);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, LCD_H_RES, STATUS_H);
    lv_obj_set_style_bg_color(bar, C_CARD, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(bar, 16, 0);

    lv_obj_t *title = label(bar, &font_de_20, C_TEXT, LV_SYMBOL_HOME "  Heizöl");
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
    lblClock = label(bar, &font_de_20, C_TEXT, "--:--");
    lv_obj_align(lblClock, LV_ALIGN_CENTER, 0, 0);
    lblWifi = label(bar, &font_de_20, C_MUTED, LV_SYMBOL_WIFI);
    lv_obj_align(lblWifi, LV_ALIGN_RIGHT_MID, 0, 0);
    lblSd = label(bar, &font_de_20, C_MUTED, LV_SYMBOL_SD_CARD);
    lv_obj_align_to(lblSd, lblWifi, LV_ALIGN_OUT_LEFT_MID, -18, 0);
    lblSensor = label(bar, &font_de_20, C_MUTED, LV_SYMBOL_EYE_OPEN);
    lv_obj_align_to(lblSensor, lblSd, LV_ALIGN_OUT_LEFT_MID, -18, 0);
}

// ---------- Übersicht ----------
void buildOverview(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 16, 0);

    tankBar = lv_bar_create(tab);
    lv_obj_set_size(tankBar, 180, 330);
    lv_obj_align(tankBar, LV_ALIGN_LEFT_MID, 10, 0);
    lv_bar_set_range(tankBar, 0, 1000);
    lv_obj_set_style_radius(tankBar, 26, LV_PART_MAIN);
    lv_obj_set_style_radius(tankBar, 0, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(tankBar, lv_color_hex(0x262c3d), LV_PART_MAIN);
    lv_obj_set_style_border_color(tankBar, C_MUTED, LV_PART_MAIN);
    lv_obj_set_style_border_width(tankBar, 3, LV_PART_MAIN);
    lv_obj_set_style_pad_all(tankBar, 6, LV_PART_MAIN);
    lv_obj_set_style_bg_color(tankBar, C_OIL, LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(tankBar, lv_color_hex(0x7a3f12), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(tankBar, LV_GRAD_DIR_VER, LV_PART_INDICATOR);
    lv_obj_set_style_anim_time(tankBar, 600, 0);

    // Skala 25/50/75 %
    for (int p = 25; p <= 75; p += 25) {
        lv_obj_t *t = label(tab, &font_de_16, C_MUTED, (String(p) + " %").c_str());
        lv_obj_align_to(t, tankBar, LV_ALIGN_OUT_RIGHT_BOTTOM, 8, -(330 - 12) * p / 100 + 8);
    }
    // Markierung der Warnschwelle
    tankWarnLine = lv_obj_create(tab);
    lv_obj_remove_style_all(tankWarnLine);
    lv_obj_set_size(tankWarnLine, 168, 3);
    lv_obj_set_style_bg_color(tankWarnLine, C_WARN, 0);
    lv_obj_set_style_bg_opa(tankWarnLine, LV_OPA_80, 0);

    lv_obj_t *col = lv_obj_create(tab);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, 520, 340);
    lv_obj_align(col, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 6, 0);

    lblPct = label(col, &font_num_128, C_TEXT, "-- %");
    lv_obj_t *r = lv_obj_create(col);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(r, 12, 0);
    lblLiters = label(r, &font_de_48, C_TEXT, "– l");
    lblOf = label(r, &font_de_28, C_MUTED, "");
    lv_obj_set_style_pad_bottom(lblOf, 6, 0);

    chip = lv_obj_create(col);
    lv_obj_remove_style_all(chip);
    lv_obj_set_size(chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(chip, 20, 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(chip, 16, 0);
    lv_obj_set_style_pad_ver(chip, 6, 0);
    chipLbl = label(chip, &font_de_20, lv_color_white(), "");

    lblInfo = label(col, &font_de_20, C_MUTED, "");
    lv_obj_set_style_text_line_space(lblInfo, 6, 0);
}

void updateOverview() {
    const Reading &r = level::current();
    LevelState st = level::state();
    Settings &s = settings::get();
    lv_color_t col = stateColor(st);

    lv_bar_set_value(tankBar, r.valid ? (int)(r.pct * 10) : 0, LV_ANIM_ON);
    lv_color_t fill = st == LevelState::Critical ? C_CRIT : st == LevelState::Warn ? C_WARN : C_OIL;
    lv_obj_set_style_bg_color(tankBar, fill, LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(tankBar, lv_color_darken(fill, LV_OPA_40), LV_PART_INDICATOR);
    lv_obj_align_to(tankWarnLine, tankBar, LV_ALIGN_BOTTOM_MID, 0, -6 - (330 - 12) * s.warnPct / 100);

    if (r.valid) {
        lv_label_set_text(lblPct, (fmtNum(r.pct, 1) + " %").c_str());
        lv_label_set_text(lblLiters, (fmtNum(r.liters, 0) + " l").c_str());
    } else {
        lv_label_set_text(lblPct, "-- %");
        lv_label_set_text(lblLiters, "– l");
    }
    lv_obj_set_style_text_color(lblPct, st == LevelState::Ok ? C_TEXT : col, 0);
    lv_label_set_text(lblOf, ("von " + fmtNum(s.capacityL, 0) + " l").c_str());
    lv_obj_set_style_bg_color(chip, col, 0);
    String chipText = String(st == LevelState::Ok ? LV_SYMBOL_OK "  " : LV_SYMBOL_WARNING "  ") + level::stateText(st);
    lv_label_set_text(chipLbl, chipText.c_str());

    String info;
    float avg = storage::avgPerDay(7);
    if (avg > 0) {
        info += "Ø Verbrauch (7 Tage): " + fmtNum(avg, 1) + " l/Tag\n";
        if (r.valid) info += "Reicht noch ca. " + fmtNum(r.liters / avg, 0) + " Tage\n";
    } else {
        info += "Verbrauch: noch zu wenig Verlaufsdaten\n";
    }
    info += "Letzte 24 h: " + fmtNum(storage::consumptionLiters(24), 1) + " l   ·   Abstand: " +
            (r.valid ? fmtNum(r.distance, 0) + " mm" : String("–"));
    lv_label_set_text(lblInfo, info.c_str());
}

// ---------- Verlauf ----------
void chartDrawEvent(lv_event_t *e) {
    auto *dsc = lv_event_get_draw_part_dsc(e);
    if (!dsc->text || dsc->part != LV_PART_TICKS) return;
    if (dsc->id == LV_CHART_AXIS_PRIMARY_X) {
        uint32_t hours = RANGE_HOURS[rangeIdx];
        int ticks = 5;
        long ago = (long)hours * (ticks - 1 - dsc->value) / (ticks - 1);
        if (ago == 0) lv_snprintf(dsc->text, dsc->text_length, "jetzt");
        else if (hours <= 24) lv_snprintf(dsc->text, dsc->text_length, "-%ld h", ago);
        else lv_snprintf(dsc->text, dsc->text_length, "-%ld T", ago / 24);
    } else if (dsc->id == LV_CHART_AXIS_PRIMARY_Y) {
        lv_snprintf(dsc->text, dsc->text_length, "%d %%", (int)dsc->value);
    }
}

void updateChart() {
    uint32_t hours = RANGE_HOURS[rangeIdx];
    time_t now = time(nullptr);
    time_t from = now - (time_t)hours * 3600;
    // Zeitachse in CHART_POINTS Abschnitte teilen, je Abschnitt Mittelwert
    static float sum[CHART_POINTS];
    static uint16_t cnt[CHART_POINTS];
    memset(sum, 0, sizeof(sum));
    memset(cnt, 0, sizeof(cnt));
    int buckets = min<int>(CHART_POINTS, hours);
    float minL = 1e9, maxL = -1;
    for (size_t i = 0; i < storage::historyCount(); i++) {
        const Sample &s = storage::historyAt(i);
        if (s.t < from || s.t > now) continue;
        int b = (int)((int64_t)(s.t - from) * buckets / ((time_t)hours * 3600));
        b = constrain(b, 0, buckets - 1);
        sum[b] += s.pct;
        cnt[b]++;
        minL = min(minL, s.liters);
        maxL = max(maxL, s.liters);
    }
    int n = 0;
    for (int b = 0; b < buckets; b++) {
        chartData[b] = cnt[b] ? (lv_coord_t)(sum[b] / cnt[b] + 0.5f) : LV_CHART_POINT_NONE;
        if (cnt[b]) n++;
    }
    lv_chart_set_point_count(chart, buckets);
    lv_chart_set_ext_y_array(chart, ser, chartData);
    lv_chart_refresh(chart);

    if (n == 0) {
        lv_label_set_text(lblChartInfo, "Noch keine Messwerte in diesem Zeitraum. Es wird zu jeder vollen Stunde protokolliert.");
    } else {
        String t = "Verbrauch im Zeitraum: " + fmtNum(storage::consumptionLiters(hours), 1) + " l   ·   Min " +
                   fmtNum(minL, 0) + " l   ·   Max " + fmtNum(maxL, 0) + " l";
        lv_label_set_text(lblChartInfo, t.c_str());
    }
}

void rangeEvent(lv_event_t *e) {
    rangeIdx = lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
    if (rangeIdx < 0 || rangeIdx > 3) rangeIdx = 1;
    updateChart();
}

void buildHistory(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 12, 0);
    static const char *map[] = {"24 h", "7 Tage", "30 Tage", "90 Tage", ""};
    rangeBtns = lv_btnmatrix_create(tab);
    lv_btnmatrix_set_map(rangeBtns, map);
    lv_btnmatrix_set_btn_ctrl_all(rangeBtns, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(rangeBtns, true);
    lv_btnmatrix_set_btn_ctrl(rangeBtns, rangeIdx, LV_BTNMATRIX_CTRL_CHECKED);
    lv_obj_set_size(rangeBtns, 520, 56);
    lv_obj_set_style_pad_all(rangeBtns, 4, 0);
    lv_obj_set_style_pad_gap(rangeBtns, 6, 0);
    lv_obj_set_style_text_font(rangeBtns, &font_de_20, 0);
    lv_obj_align(rangeBtns, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(rangeBtns, rangeEvent, LV_EVENT_VALUE_CHANGED, nullptr);

    chart = lv_chart_create(tab);
    lv_obj_set_size(chart, 700, 230);
    lv_obj_align(chart, LV_ALIGN_TOP_RIGHT, -10, 62);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart, 5, 5);
    lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_Y, 6, 3, 5, 2, true, 60);
    lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_X, 6, 3, 5, 2, true, 30);
    lv_obj_set_style_text_font(chart, &font_de_16, LV_PART_TICKS);
    lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);  // keine Punkte, nur Linie
    lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(chart, C_CARD, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_add_event_cb(chart, chartDrawEvent, LV_EVENT_DRAW_PART_BEGIN, nullptr);
    ser = lv_chart_add_series(chart, C_OIL, LV_CHART_AXIS_PRIMARY_Y);

    lblChartInfo = label(tab, &font_de_20, C_MUTED, "");
    lv_obj_set_width(lblChartInfo, 740);
    lv_label_set_long_mode(lblChartInfo, LV_LABEL_LONG_WRAP);
    lv_obj_align(lblChartInfo, LV_ALIGN_BOTTOM_MID, 0, 0);
}

// ---------- Einstellungen ----------
void loadSettingsFields() {
    Settings &s = settings::get();
    lv_textarea_set_text(taTank, String((int)s.capacityL).c_str());
    lv_textarea_set_text(taFull, String((int)s.distFullMm).c_str());
    lv_textarea_set_text(taEmpty, String((int)s.distEmptyMm).c_str());
    if (s.blinkInIdle) lv_obj_add_state(swBlink, LV_STATE_CHECKED); else lv_obj_clear_state(swBlink, LV_STATE_CHECKED);
    lv_slider_set_value(slWarn, s.warnPct, LV_ANIM_OFF);
    lv_slider_set_value(slCrit, s.critPct, LV_ANIM_OFF);
    lv_slider_set_value(slIdle, s.idleTimeoutS / 10, LV_ANIM_OFF);
}

void updateSliderLabels() {
    lv_label_set_text_fmt(lblWarn, "Warnung unter %d %%", (int)lv_slider_get_value(slWarn));
    lv_label_set_text_fmt(lblCrit, "Kritisch unter %d %%", (int)lv_slider_get_value(slCrit));
    lv_label_set_text_fmt(lblIdle, "Ruhemodus nach %d s", (int)lv_slider_get_value(slIdle) * 10);
}

void toast(const char *text) {
    lv_obj_t *m = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(m, lv_color_hex(0x2f3a55), 0);
    lv_obj_set_style_radius(m, 12, 0);
    lv_obj_set_style_border_width(m, 0, 0);
    label(m, &font_de_20, C_TEXT, text);
    lv_obj_align(m, LV_ALIGN_TOP_MID, 0, STATUS_H + 10);
    lv_obj_del_delayed(m, 2500);
}

void saveSettings(lv_event_t *) {
    Settings c = settings::get();
    c.capacityL = atoi(lv_textarea_get_text(taTank));
    c.distFullMm = atoi(lv_textarea_get_text(taFull));
    c.distEmptyMm = atoi(lv_textarea_get_text(taEmpty));
    if (!settings::tankValid(c)) {
        toast(LV_SYMBOL_WARNING "  Ungültig: \"leer\" muss mind. 50 mm größer als \"voll\" sein");
        return;
    }
    c.blinkInIdle = lv_obj_has_state(swBlink, LV_STATE_CHECKED);
    c.warnPct = lv_slider_get_value(slWarn);
    c.critPct = min<int>(lv_slider_get_value(slCrit), c.warnPct);
    c.idleTimeoutS = lv_slider_get_value(slIdle) * 10;
    settings::get() = c;
    settings::save();
    level::measureNow();
    loadSettingsFields();
    updateSliderLabels();
    toast(storage::sdOk() ? LV_SYMBOL_OK "  Gespeichert" : LV_SYMBOL_OK "  Gespeichert (ohne SD-Karte nur intern)");
}

void sliderEvent(lv_event_t *e) {
    if (lv_event_get_target(e) == slWarn && lv_slider_get_value(slCrit) > lv_slider_get_value(slWarn))
        lv_slider_set_value(slCrit, lv_slider_get_value(slWarn), LV_ANIM_OFF);
    if (lv_event_get_target(e) == slCrit && lv_slider_get_value(slCrit) > lv_slider_get_value(slWarn))
        lv_slider_set_value(slWarn, lv_slider_get_value(slCrit), LV_ANIM_OFF);
    updateSliderLabels();
}

void calFull(lv_event_t *) {
    toast(level::calibrateFullNow() ? LV_SYMBOL_OK "  Aktueller Abstand = VOLL" : LV_SYMBOL_WARNING "  Nicht möglich (Sensorfehler oder unplausibel)");
    loadSettingsFields();
}

void calEmpty(lv_event_t *) {
    toast(level::calibrateEmptyNow() ? LV_SYMBOL_OK "  Aktueller Abstand = LEER" : LV_SYMBOL_WARNING "  Nicht möglich (Sensorfehler oder unplausibel)");
    loadSettingsFields();
}

void blinkTestCb(lv_event_t *) { power::blinkTest(10000); }
void sleepCb(lv_event_t *) { power::sleepNow(); }

lv_obj_t *slider(lv_obj_t *parent, lv_obj_t **lbl, int minV, int maxV) {
    *lbl = label(parent, &font_de_20, C_TEXT, "");
    lv_obj_t *sl = lv_slider_create(parent);
    lv_obj_set_width(sl, lv_pct(95));
    lv_slider_set_range(sl, minV, maxV);
    lv_obj_add_event_cb(sl, sliderEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    return sl;
}

lv_obj_t *switchRow(lv_obj_t *parent, const char *text) {
    lv_obj_t *r = row(parent);
    lv_obj_t *l = label(r, &font_de_20, C_TEXT, text);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    return lv_switch_create(r);
}

void rebuildWifiList();
void openWifiModal(lv_event_t *);

void wifiDeleteCb(lv_event_t *e) {
    net::removeNetwork((int)(intptr_t)lv_event_get_user_data(e));
    rebuildWifiList();
}

void rebuildWifiList() {
    lv_obj_clean(wifiList);
    if (net::networkCount() == 0) label(wifiList, &font_de_20, C_MUTED, "Noch kein WLAN gespeichert.");
    for (int i = 0; i < net::networkCount(); i++) {
        lv_obj_t *r = row(wifiList);
        label(r, &font_de_20, C_TEXT, (String(LV_SYMBOL_WIFI "  ") + net::networkSsid(i)).c_str());
        lv_obj_t *b = lv_btn_create(r);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x5a2a2a), 0);
        lv_obj_add_event_cb(b, wifiDeleteCb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        label(b, &font_de_20, C_TEXT, LV_SYMBOL_TRASH);
    }
}

void buildSettings(lv_obj_t *tab) {
    settingsTab = tab;
    lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(tab, 16, 0);
    lv_obj_set_style_pad_row(tab, 14, 0);

    lv_obj_t *c = card(tab, "Tank & Kalibrierung");
    taTank = labeledField(c, "Tankvolumen (Liter)", true);
    taFull = labeledField(c, "Abstand bei VOLL (mm)", true);
    taEmpty = labeledField(c, "Abstand bei LEER (mm)", true);
    lv_obj_t *r = row(c);
    button(r, "Jetzt = VOLL", calFull);
    button(r, "Jetzt = LEER", calEmpty);
    label(c, &font_de_16, C_MUTED, "Abstand Sensor bis Öloberfläche. \"Jetzt = …\" übernimmt den aktuellen Messwert.");

    c = card(tab, "Warnung & Ruhemodus");
    slWarn = slider(c, &lblWarn, 1, 50);
    slCrit = slider(c, &lblCrit, 1, 50);
    slIdle = slider(c, &lblIdle, 1, 60);  // x10 s
    swBlink = switchRow(c, "Display blinkt im Ruhemodus bei niedrigem Füllstand");
    r = row(c);
    button(r, "Blinktest (10 s)", blinkTestCb);
    button(r, "Ruhemodus jetzt", sleepCb);

    lv_obj_t *saveRow = row(tab);
    lv_obj_set_flex_align(saveRow, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    button(saveRow, LV_SYMBOL_SAVE "  Speichern", saveSettings, lv_color_hex(0x2d6a3e));

    c = card(tab, "WLAN");
    wifiList = lv_obj_create(c);
    lv_obj_remove_style_all(wifiList);
    lv_obj_set_size(wifiList, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wifiList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(wifiList, 8, 0);
    button(c, LV_SYMBOL_PLUS "  Netzwerk hinzufügen", openWifiModal);
    rebuildWifiList();

    c = card(tab, "Info");
    lblSysInfo = label(c, &font_de_20, C_MUTED, "");
    lv_obj_set_style_text_line_space(lblSysInfo, 6, 0);

    loadSettingsFields();
    updateSliderLabels();
}

void updateSysInfo() {
    char up[32];
    uint32_t s = millis() / 1000;
    snprintf(up, sizeof(up), "%lu T %02lu:%02lu", (unsigned long)(s / 86400), (unsigned long)(s / 3600 % 24),
             (unsigned long)(s / 60 % 60));
    String t = "Firmware " FW_VERSION "\n";
    t += "WLAN: " + (net::connected() ? net::ssid() + " (" + String(net::rssi()) + " dBm)" : String("nicht verbunden")) + "\n";
    t += "Adresse: http://" + net::ip() + "  ·  http://" + String(HOSTNAME) + ".local\n";
    t += "SD-Karte: " + (storage::sdOk() ? fmtNum(storage::sdFreeBytes() / 1048576.0, 0) + " MB frei" : String("nicht gefunden")) + "\n";
    t += "Verlaufswerte: " + String((unsigned)storage::historyCount()) + "  ·  Laufzeit " + up + "\n";
    t += "Freier Speicher: " + String(ESP.getFreeHeap() / 1024) + " kB intern, " + String(ESP.getFreePsram() / 1024) + " kB PSRAM";
    lv_label_set_text(lblSysInfo, t.c_str());
}

// ---------- WLAN-Dialog ----------
void closeWifiModal(lv_event_t * = nullptr) {
    if (!wifiModal) return;
    kbHide();
    lv_obj_del(wifiModal);
    wifiModal = nullptr;
}

void scanItemCb(lv_event_t *e) {
    lv_obj_t *btn = lv_event_get_target(e);
    lv_textarea_set_text(taSsid, lv_list_get_btn_text(scanList, btn));
    lv_obj_add_state(taPass, LV_STATE_FOCUSED);
    lv_event_send(taPass, LV_EVENT_FOCUSED, nullptr);
}

void scanCb(lv_event_t * = nullptr) {
    net::startScan();
    lv_label_set_text(lblScan, "Suche…");
    lv_obj_clean(scanList);
}

void connectCb(lv_event_t *) {
    String ssid = lv_textarea_get_text(taSsid);
    ssid.trim();
    if (ssid.isEmpty()) {
        toast(LV_SYMBOL_WARNING "  Bitte ein Netzwerk wählen");
        return;
    }
    net::addNetwork(ssid, lv_textarea_get_text(taPass));
    closeWifiModal();
    rebuildWifiList();
    toast((String(LV_SYMBOL_WIFI "  Verbinde mit ") + ssid).c_str());
}

void openWifiModal(lv_event_t *) {
    if (wifiModal) return;
    wifiModal = lv_obj_create(lv_layer_top());
    lv_obj_set_size(wifiModal, 800, 480);
    lv_obj_set_style_bg_color(wifiModal, C_BG, 0);
    lv_obj_set_style_radius(wifiModal, 0, 0);
    lv_obj_set_style_border_width(wifiModal, 0, 0);
    lv_obj_set_style_pad_all(wifiModal, 12, 0);
    lv_obj_clear_flag(wifiModal, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = label(wifiModal, &font_de_28, C_TEXT, LV_SYMBOL_WIFI "  WLAN hinzufügen");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 4);
    lv_obj_t *close = button(wifiModal, LV_SYMBOL_CLOSE, closeWifiModal);
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, 0, 0);

    scanList = lv_list_create(wifiModal);
    lv_obj_set_size(scanList, 330, 190);
    lv_obj_align(scanList, LV_ALIGN_TOP_LEFT, 0, 56);
    lv_obj_set_style_text_font(scanList, &font_de_20, 0);
    lblScan = label(wifiModal, &font_de_16, C_MUTED, "");
    lv_obj_align(lblScan, LV_ALIGN_TOP_LEFT, 4, 252);
    lv_obj_t *rescan = button(wifiModal, LV_SYMBOL_REFRESH "  Suchen", scanCb);
    lv_obj_align(rescan, LV_ALIGN_TOP_LEFT, 200, 240);

    lv_obj_t *l = label(wifiModal, &font_de_20, C_TEXT, "Netzwerkname (SSID)");
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 350, 60);
    taSsid = textarea(wifiModal, false, 420);
    lv_obj_align(taSsid, LV_ALIGN_TOP_LEFT, 350, 88);
    l = label(wifiModal, &font_de_20, C_TEXT, "Passwort");
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 350, 140);
    taPass = textarea(wifiModal, false, 420);
    lv_textarea_set_password_mode(taPass, true);
    lv_obj_align(taPass, LV_ALIGN_TOP_LEFT, 350, 168);
    lv_obj_t *ok = button(wifiModal, LV_SYMBOL_OK "  Verbinden", connectCb, lv_color_hex(0x2d6a3e));
    lv_obj_align(ok, LV_ALIGN_TOP_RIGHT, -10, 222);
    scanCb();
}

void updateWifiScan() {
    if (!wifiModal) return;
    int n = net::scanResult();
    if (n < 0 || lv_obj_get_child_cnt(scanList) > 0) return;
    lv_label_set_text_fmt(lblScan, "%d Netze gefunden", n);
    for (int i = 0; i < n && i < 20; i++) {
        String s = net::scanSsid(i);
        if (s.isEmpty()) continue;
        lv_obj_t *b = lv_list_add_btn(scanList, net::scanEncrypted(i) ? LV_SYMBOL_WIFI : LV_SYMBOL_EYE_OPEN, s.c_str());
        lv_obj_add_event_cb(b, scanItemCb, LV_EVENT_CLICKED, nullptr);
    }
    if (n == 0) lv_list_add_text(scanList, "Keine Netze gefunden");
}

// ---------- Ruhebildschirm ----------
void buildIdle() {
    scrIdle = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scrIdle, lv_color_black(), 0);
    idlePct = label(scrIdle, &font_num_128, C_TEXT, "");
    lv_obj_align(idlePct, LV_ALIGN_CENTER, 0, -60);
    idleState = label(scrIdle, &font_de_48, C_TEXT, "");
    lv_obj_align(idleState, LV_ALIGN_CENTER, 0, 60);
    idleClock = label(scrIdle, &font_de_28, C_MUTED, "");
    lv_obj_align(idleClock, LV_ALIGN_BOTTOM_MID, 0, -30);
}

void updateIdle() {
    const Reading &r = level::current();
    LevelState st = level::state();
    lv_label_set_text(idlePct, r.valid ? (fmtNum(r.pct, 0) + " %").c_str() : "-- %");
    lv_obj_set_style_text_color(idlePct, stateColor(st), 0);
    String s = String(LV_SYMBOL_WARNING "  ") + level::stateText(st);
    lv_label_set_text(idleState, s.c_str());
    lv_obj_set_style_text_color(idleState, stateColor(st), 0);
    lv_obj_align(idlePct, LV_ALIGN_CENTER, 0, -60);
    lv_obj_align(idleState, LV_ALIGN_CENTER, 0, 60);
}

void updateStatusBar() {
    if (net::timeSynced()) {
        static const char *days[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
        time_t now = time(nullptr);
        struct tm tm;
        localtime_r(&now, &tm);
        char buf[40];
        snprintf(buf, sizeof(buf), "%s %02d.%02d.%04d  %02d:%02d", days[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1,
                 tm.tm_year + 1900, tm.tm_hour, tm.tm_min);
        lv_label_set_text(lblClock, buf);
        lv_label_set_text(idleClock, buf);
    } else {
        lv_label_set_text(lblClock, "Uhrzeit wird gesucht…");
    }
    if (net::connected()) {
        lv_label_set_text_fmt(lblWifi, LV_SYMBOL_WIFI " %s", net::ssid().c_str());
        int q = net::rssi();
        lv_obj_set_style_text_color(lblWifi, q > -67 ? C_OK : q > -80 ? C_WARN : C_CRIT, 0);
    } else {
        lv_label_set_text(lblWifi, LV_SYMBOL_WIFI " offline");
        lv_obj_set_style_text_color(lblWifi, C_MUTED, 0);
    }
    lv_obj_set_style_text_color(lblSd, storage::sdOk() ? C_OK : C_CRIT, 0);
    LevelState st = level::state();
    lv_obj_set_style_text_color(lblSensor, st == LevelState::SensorError ? C_CRIT : st == LevelState::Unknown ? C_MUTED : C_OK, 0);
    lv_obj_align_to(lblSd, lblWifi, LV_ALIGN_OUT_LEFT_MID, -18, 0);
    lv_obj_align_to(lblSensor, lblSd, LV_ALIGN_OUT_LEFT_MID, -18, 0);
}

void tabChanged(lv_event_t *e) {
    kbHide();
    if (lv_tabview_get_tab_act(lv_event_get_target(e)) == 1) updateChart();
}
}  // namespace

namespace ui {
void begin() {
    scrMain = lv_scr_act();
    lv_obj_set_style_bg_color(scrMain, C_BG, 0);
    lv_obj_clear_flag(scrMain, LV_OBJ_FLAG_SCROLLABLE);
    buildStatusBar(scrMain);

    lv_obj_t *tv = lv_tabview_create(scrMain, LV_DIR_BOTTOM, TAB_H);
    lv_obj_set_size(tv, LCD_H_RES, LCD_V_RES - STATUS_H);
    lv_obj_align(tv, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(tv, C_BG, 0);
    lv_obj_t *btns = lv_tabview_get_tab_btns(tv);
    lv_obj_set_style_text_font(btns, &font_de_20, 0);
    lv_obj_set_style_bg_color(btns, C_CARD, 0);
    lv_obj_add_event_cb(tv, tabChanged, LV_EVENT_VALUE_CHANGED, nullptr);
    buildOverview(lv_tabview_add_tab(tv, LV_SYMBOL_HOME "  Übersicht"));
    buildHistory(lv_tabview_add_tab(tv, LV_SYMBOL_IMAGE "  Verlauf"));
    buildSettings(lv_tabview_add_tab(tv, LV_SYMBOL_SETTINGS "  Einstellungen"));

    buildIdle();

    kb = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(kb, LCD_H_RES, 230);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(kb, &font_de_20, 0);
    lv_obj_add_event_cb(kb, kbEvent, LV_EVENT_ALL, nullptr);
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);

    updateStatusBar();
    updateOverview();
}

void loop() {
    static uint32_t last = 0, lastChart = 0, lastInfo = 0;
    uint32_t now = millis();
    if (now - last < 500) return;
    last = now;
    updateStatusBar();
    if (lv_scr_act() == scrIdle) {
        updateIdle();
        return;
    }
    updateOverview();
    updateWifiScan();
    if (now - lastInfo > 2000) { lastInfo = now; updateSysInfo(); }
    if (now - lastChart > 60000) { lastChart = now; updateChart(); }
}

void showIdle(bool idle) {
    if (idle) {
        closeWifiModal();
        kbHide();
        updateIdle();
        lv_scr_load(scrIdle);
    } else {
        lv_scr_load(scrMain);
        updateOverview();
    }
}
}  // namespace ui
