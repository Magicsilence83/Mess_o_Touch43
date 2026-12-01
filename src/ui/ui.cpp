// Touch-Oberfläche: Statusleiste, Übersicht mit Tank, Verlauf, Einstellungen, Ruhebildschirm.
#include "ui.h"
#include <Arduino.h>
#include <time.h>
#include "../app/forecast.h"
#include "../app/level.h"
#include "../app/net.h"
#include "../app/ota.h"
#include "../app/power.h"
#include "../app/settings.h"
#include "../app/storage.h"
#include "../app/sysinfo.h"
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
lv_obj_t *lblClock, *lblWifi, *lblSd, *lblSensor, *lblWeather;
lv_obj_t *updateBox = nullptr, *updateLbl, *updateBar;
lv_obj_t *blankObj = nullptr;
lv_obj_t *tankBar, *tankWarnLine, *lblPct, *lblLiters, *lblOf, *chip, *chipLbl, *lblInfo;
lv_obj_t *chart, *rangeBtns, *lblChartInfo;
lv_chart_series_t *ser, *serFc;
lv_obj_t *idlePct, *idleState, *idleClock, *idleInfo;
lv_obj_t *kb;
lv_obj_t *tabview, *settingsTab;
lv_obj_t *saveBar;
lv_obj_t *taTank, *taFull, *taEmpty, *taNoEcho, *slWarn, *slCrit, *slIdle, *lblWarn, *lblCrit, *lblIdle, *swBlink;
lv_obj_t *swChartLiters, *swChartThresh, *taPlz, *lblForecast;
lv_obj_t *wifiList, *lblSysInfo;
lv_obj_t *wifiModal = nullptr, *scanList, *taSsid, *taPass, *lblScan;
uint32_t scanRetryAt = 0;  // 0 = kein erneuter Scan geplant

// Ungespeicherte Änderungen im Einstellungsreiter (je Karte getrennt, damit eine Änderung
// über die Webseite die nicht bearbeiteten Felder trotzdem aktualisieren kann)
enum : uint8_t { DIRTY_TANK = 1, DIRTY_DISPLAY = 2 };
uint8_t dirty = 0;
bool loadingFields = false;   // Felder werden gerade per Programm gefüllt -> nicht "geändert"
uint32_t shownRevision = 0;   // settings::revision(), auf dem die Felder beruhen

constexpr int TAB_SETTINGS = 2;
constexpr int SAVE_BAR_H = 64;

constexpr int CHART_POINTS = 240;
lv_coord_t chartData[CHART_POINTS], chartFc[CHART_POINTS];
// Zeiträume des Verlaufs. Die Anzahl Beschriftungen ist so gewählt, dass sie auf glatte Werte
// fallen: 24 h -> alle 6 h, 7 Tage -> täglich, 30 Tage -> alle 5 Tage, 90 Tage und Prognose -> alle 15 Tage
struct Range {
    uint32_t pastH, futureH;
    uint8_t ticks;
};
const Range RANGES[] = {{24, 0, 5}, {24 * 7, 0, 8}, {24 * 30, 0, 7}, {24 * 90, 0, 7}, {24 * 30, 24 * 90, 9}};
constexpr int RANGE_FORECAST = 4;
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

// Text nur setzen, wenn er sich ändert: lv_label_set_text zeichnet sonst jedes Mal neu
// (bei der 128-px-Prozentzahl spürbar).
void setText(lv_obj_t *l, const char *text) {
    if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}
void setText(lv_obj_t *l, const String &text) { setText(l, text.c_str()); }

// Textfarbe nur setzen, wenn sie sich ändert (sonst wird das Objekt neu gezeichnet)
void setTextColor(lv_obj_t *o, lv_color_t c) {
    if (lv_obj_get_style_text_color(o, 0).full != c.full) lv_obj_set_style_text_color(o, c, 0);
}
void setBgColor(lv_obj_t *o, lv_color_t c, lv_style_selector_t sel = 0) {
    if (lv_obj_get_style_bg_color(o, sel).full != c.full) lv_obj_set_style_bg_color(o, c, sel);
}

lv_color_t stateColor(LevelState st) {
    switch (st) {
        case LevelState::Ok: return C_OK;
        case LevelState::Warn: return C_WARN;
        case LevelState::Critical:
        case LevelState::SensorError: return C_CRIT;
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

// ---------- Ungespeicherte Änderungen ----------
// Unterer Innenabstand des Einstellungsreiters: Platz für die Speichern-Leiste lassen
int settingsBottomPad() { return dirty ? SAVE_BAR_H + 16 : 16; }

// Setzt den unteren Innenabstand und hält die (schwebende) Speichern-Leiste am unteren Rand
void setSettingsPad(int pad) {
    lv_obj_set_style_pad_bottom(settingsTab, pad, 0);
    lv_obj_align(saveBar, LV_ALIGN_BOTTOM_MID, 0, pad);
}

void markDirty(uint8_t what) {
    if (loadingFields || (dirty & what)) return;
    dirty |= what;
    lv_obj_clear_flag(saveBar, LV_OBJ_FLAG_HIDDEN);
    // bei offener Tastatur bleibt deren Abstand, sonst springt das Eingabefeld weg
    if (lv_obj_has_flag(kb, LV_OBJ_FLAG_HIDDEN)) setSettingsPad(settingsBottomPad());
}

void clearDirty() {
    dirty = 0;
    lv_obj_add_flag(saveBar, LV_OBJ_FLAG_HIDDEN);
    if (lv_obj_has_flag(kb, LV_OBJ_FLAG_HIDDEN)) setSettingsPad(settingsBottomPad());
}

// ---------- Bildschirmtastatur ----------
void kbHide() {
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(kb, nullptr);
    setSettingsPad(settingsBottomPad());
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
            setSettingsPad(260);
            lv_obj_scroll_to_view_recursive(ta, LV_ANIM_ON);
        }
    } else if (code == LV_EVENT_DEFOCUSED) {
        kbHide();
    } else if (code == LV_EVENT_VALUE_CHANGED && (ta == taTank || ta == taFull || ta == taEmpty || ta == taNoEcho)) {
        markDirty(DIRTY_TANK);
    } else if (code == LV_EVENT_VALUE_CHANGED && ta == taPlz) {
        markDirty(DIRTY_DISPLAY);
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
    lblWeather = label(bar, &font_de_20, C_MUTED, "");
    lv_obj_align_to(lblWeather, title, LV_ALIGN_OUT_RIGHT_MID, 22, 0);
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

String forecastLine();

String stateLine(LevelState st) {
    return String(st == LevelState::Ok ? LV_SYMBOL_OK "  " : LV_SYMBOL_WARNING "  ") + level::stateText(st);
}

void updateOverview() {
    const Reading &r = level::current();
    LevelState st = level::state();
    Settings &s = settings::get();
    lv_color_t col = stateColor(st);

    lv_bar_set_value(tankBar, r.valid ? (int)(r.pct * 10) : 0, LV_ANIM_ON);  // ohne Änderung kein Neuzeichnen
    static int lastStateIdx = -1;
    if ((int)st != lastStateIdx) {  // Farben nur bei Zustandswechsel setzen
        lastStateIdx = (int)st;
        lv_color_t fill = st == LevelState::Critical ? C_CRIT : st == LevelState::Warn ? C_WARN : C_OIL;
        lv_obj_set_style_bg_color(tankBar, fill, LV_PART_INDICATOR);
        lv_obj_set_style_bg_grad_color(tankBar, lv_color_darken(fill, LV_OPA_40), LV_PART_INDICATOR);
        lv_obj_set_style_text_color(lblPct, st == LevelState::Ok ? C_TEXT : col, 0);
        lv_obj_set_style_bg_color(chip, col, 0);
    }
    lv_obj_align_to(tankWarnLine, tankBar, LV_ALIGN_BOTTOM_MID, 0, -6 - (330 - 12) * s.warnPct / 100);

    if (r.valid) {
        setText(lblPct, fmtNum(r.pct, 1) + " %");
        setText(lblLiters, fmtNum(r.liters, 0) + " l");
    } else {
        setText(lblPct, "-- %");
        setText(lblLiters, "– l");
    }
    setText(lblOf, "von " + fmtNum(s.capacityL, 0) + " l");
    setText(chipLbl, stateLine(st));

    String info;
    float avg = storage::avgPerDay(7);
    String fl = forecastLine();
    if (avg > 0 || fl.length()) {
        info += avg > 0 ? "Ø Verbrauch (7 Tage): " + fmtNum(avg, 1) + " l/Tag\n" : String("Ø Verbrauch: noch keine 7 Tage\n");
        if (fl.length()) info += "Prognose: " + fl + "\n";
        else if (r.valid && avg > 0) info += "Reicht noch ca. " + fmtNum(r.liters / avg, 0) + " Tage\n";
    } else {
        info += "Verbrauch: noch zu wenig Verlaufsdaten\n";
    }
    info += "Letzte 24 h: " + fmtNum(storage::consumptionLiters(24), 1) + " l   ·   Abstand: " +
            (r.valid ? fmtNum(r.distance, 0) + " mm" : String("–"));
    setText(lblInfo, info);
}

// ---------- Verlauf ----------
// Prognosedatum in `days` Tagen als "TT.MM.JJ"
String fcDate(int days) {
    time_t t = time(nullptr) + (time_t)days * 86400;
    struct tm tm;
    localtime_r(&t, &tm);
    char b[12];
    strftime(b, sizeof(b), "%d.%m.%y", &tm);
    return b;
}

// Kurzfassung der Prognose, z. B. "Warnung 14.01.27 · leer 03.03.27"; "" ohne Prognose
String forecastLine() {
    const forecast::Result &f = forecast::current();
    if (!f.valid) return "";
    String t;
    if (!f.warnReached) t += f.daysToWarn > 0 ? "Warnung " + fcDate(f.daysToWarn) : String("Warnung nicht vor 2 Jahren");
    if (f.warnReached && !f.critReached && f.daysToCrit > 0) t += "Kritisch " + fcDate(f.daysToCrit);
    if (f.daysToEmpty > 0) t += (t.length() ? "  ·  leer " : "leer ") + fcDate(f.daysToEmpty);
    if (t.length() == 0) t = f.critReached ? "Bitte nachfüllen" : "leer nicht vor 2 Jahren";
    return t;
}

void chartDrawEvent(lv_event_t *e) {
    auto *dsc = lv_event_get_draw_part_dsc(e);
    if (!dsc->text || dsc->part != LV_PART_TICKS) return;
    if (dsc->id == LV_CHART_AXIS_PRIMARY_X) {
        const Range &r = RANGES[rangeIdx];
        long span = r.pastH + r.futureH;
        long rel = span * dsc->value / (r.ticks - 1) - (long)r.pastH;  // Stunden relativ zu jetzt
        long a = labs(rel);
        char sign = rel < 0 ? '-' : '+';
        if (rel == 0) lv_snprintf(dsc->text, dsc->text_length, "jetzt");
        else if (span <= 24) lv_snprintf(dsc->text, dsc->text_length, "%c%ld h", sign, a);
        else lv_snprintf(dsc->text, dsc->text_length, "%c%ld T", sign, (a + 12) / 24);
    } else if (dsc->id == LV_CHART_AXIS_PRIMARY_Y) {
        if (settings::get().chartLiters)
            lv_snprintf(dsc->text, dsc->text_length, "%s l", fmtNum(settings::get().capacityL * dsc->value / 100, 0).c_str());
        else
            lv_snprintf(dsc->text, dsc->text_length, "%d %%", (int)dsc->value);
    }
}

// Warn- und kritische Schwelle als gestrichelte Linien über das Diagramm zeichnen
void chartThresholdEvent(lv_event_t *e) {
    const Settings &s = settings::get();
    if (!s.chartThresholds) return;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_content_coords(chart, &a);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 2;
    d.dash_width = 8;
    d.dash_gap = 6;
    const uint8_t pcts[] = {s.warnPct, s.critPct};
    const lv_color_t cols[] = {C_WARN, C_CRIT};
    for (int i = 0; i < 2; i++) {
        lv_coord_t y = a.y2 - (lv_coord_t)((int32_t)(a.y2 - a.y1) * pcts[i] / 100);
        lv_point_t p1 = {a.x1, y}, p2 = {a.x2, y};
        d.color = cols[i];
        lv_draw_line(ctx, &d, &p1, &p2);
    }
}

void updateChart() {
    const Range &rg = RANGES[rangeIdx];
    uint32_t span = rg.pastH + rg.futureH;
    time_t now = time(nullptr);
    time_t from = now - (time_t)rg.pastH * 3600;
    // Zeitachse in Abschnitte teilen, je Abschnitt Mittelwert
    static float sum[CHART_POINTS];
    static uint16_t cnt[CHART_POINTS];
    memset(sum, 0, sizeof(sum));
    memset(cnt, 0, sizeof(cnt));
    int buckets = min<int>(CHART_POINTS, span);
    auto bucketOf = [&](time_t t) {
        return constrain((int)((int64_t)(t - from) * buckets / ((time_t)span * 3600)), 0, buckets - 1);
    };
    float minL = 1e9, maxL = -1;
    for (size_t i = 0; i < storage::historyCount(); i++) {
        const Sample &s = storage::historyAt(i);
        if (s.t < from || s.t > now) continue;
        int b = bucketOf(s.t);
        sum[b] += s.pct;
        cnt[b]++;
        minL = min(minL, s.liters);
        maxL = max(maxL, s.liters);
    }
    int n = 0;
    for (int b = 0; b < buckets; b++) {
        chartData[b] = cnt[b] ? (lv_coord_t)(sum[b] / cnt[b] + 0.5f) : LV_CHART_POINT_NONE;
        if (cnt[b]) n++;
        chartFc[b] = LV_CHART_POINT_NONE;
    }
    // Prognose ab "jetzt" als zweite Linie
    if (rg.futureH && forecast::current().valid) {
        for (int b = bucketOf(now); b < buckets; b++) {
            float days = ((float)b * span / buckets - rg.pastH) / 24.0f;
            float p = forecast::projectedPct(max(0, (int)lroundf(days)));
            if (p >= 0) chartFc[b] = (lv_coord_t)(p + 0.5f);
        }
    }
    lv_chart_set_point_count(chart, buckets);
    lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_X, 6, 3, rg.ticks, 2, true, 30);
    lv_chart_set_div_line_count(chart, 5, rg.ticks);
    lv_chart_set_ext_y_array(chart, ser, chartData);
    lv_chart_set_ext_y_array(chart, serFc, chartFc);
    lv_chart_refresh(chart);

    String t;
    if (rangeIdx == RANGE_FORECAST) {
        String fl = forecastLine();
        t = fl.length() ? "Prognose (" + String(forecast::sourceText()) + "): " + fl
                        : String("Prognose: noch zu wenig Verlaufsdaten (mind. 7 Tage)");
    } else if (n == 0) {
        t = "Noch keine Messwerte in diesem Zeitraum. Es wird stündlich zur vollen Stunde protokolliert.";
    } else {
        t = "Verbrauch im Zeitraum: " + fmtNum(storage::consumptionLiters(rg.pastH), 1) + " l   ·   Min " +
            fmtNum(minL, 0) + " l   ·   Max " + fmtNum(maxL, 0) + " l";
    }
    setText(lblChartInfo, t);
}

void rangeEvent(lv_event_t *e) {
    rangeIdx = lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
    if (rangeIdx < 0 || rangeIdx > RANGE_FORECAST) rangeIdx = 1;
    updateChart();
}

void buildHistory(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 12, 0);
    static const char *map[] = {"24 h", "7 Tage", "30 Tage", "90 Tage", "Prognose", ""};
    rangeBtns = lv_btnmatrix_create(tab);
    lv_btnmatrix_set_map(rangeBtns, map);
    lv_btnmatrix_set_btn_ctrl_all(rangeBtns, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(rangeBtns, true);
    lv_btnmatrix_set_btn_ctrl(rangeBtns, rangeIdx, LV_BTNMATRIX_CTRL_CHECKED);
    lv_obj_set_size(rangeBtns, 660, 56);
    lv_obj_set_style_pad_all(rangeBtns, 4, 0);
    lv_obj_set_style_pad_gap(rangeBtns, 6, 0);
    lv_obj_set_style_text_font(rangeBtns, &font_de_20, 0);
    lv_obj_align(rangeBtns, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(rangeBtns, rangeEvent, LV_EVENT_VALUE_CHANGED, nullptr);

    chart = lv_chart_create(tab);
    lv_obj_set_size(chart, 690, 230);
    lv_obj_align(chart, LV_ALIGN_TOP_RIGHT, -10, 62);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart, 5, 5);
    lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_Y, 6, 3, 5, 2, true, 70);
    lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_X, 6, 3, 5, 2, true, 30);
    lv_obj_set_style_text_font(chart, &font_de_16, LV_PART_TICKS);
    lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);  // keine Punkte, nur Linie
    lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(chart, C_CARD, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_add_event_cb(chart, chartDrawEvent, LV_EVENT_DRAW_PART_BEGIN, nullptr);
    lv_obj_add_event_cb(chart, chartThresholdEvent, LV_EVENT_DRAW_POST_END, nullptr);
    ser = lv_chart_add_series(chart, C_OIL, LV_CHART_AXIS_PRIMARY_Y);
    serFc = lv_chart_add_series(chart, lv_color_hex(0x6fa8dc), LV_CHART_AXIS_PRIMARY_Y);  // Prognose

    lblChartInfo = label(tab, &font_de_20, C_MUTED, "");
    lv_obj_set_width(lblChartInfo, 740);
    lv_label_set_long_mode(lblChartInfo, LV_LABEL_LONG_WRAP);
    lv_obj_align(lblChartInfo, LV_ALIGN_BOTTOM_MID, 0, 0);
}

// ---------- Einstellungen ----------
void updateSliderLabels();

// Füllt die Felder einer Karte aus den gespeicherten Einstellungen
void loadTankFields() {
    Settings &s = settings::get();
    loadingFields = true;
    lv_textarea_set_text(taTank, String((int)s.capacityL).c_str());
    lv_textarea_set_text(taFull, String((int)s.distFullMm).c_str());
    lv_textarea_set_text(taEmpty, String((int)s.distEmptyMm).c_str());
    lv_textarea_set_text(taNoEcho, String(s.noEchoMm).c_str());
    loadingFields = false;
}

void loadDisplayFields() {
    Settings &s = settings::get();
    if (s.blinkInIdle) lv_obj_add_state(swBlink, LV_STATE_CHECKED); else lv_obj_clear_state(swBlink, LV_STATE_CHECKED);
    lv_slider_set_value(slWarn, s.warnPct, LV_ANIM_OFF);
    lv_slider_set_value(slCrit, s.critPct, LV_ANIM_OFF);
    lv_slider_set_value(slIdle, s.idleTimeoutS / 10, LV_ANIM_OFF);
    if (s.chartLiters) lv_obj_add_state(swChartLiters, LV_STATE_CHECKED); else lv_obj_clear_state(swChartLiters, LV_STATE_CHECKED);
    if (s.chartThresholds) lv_obj_add_state(swChartThresh, LV_STATE_CHECKED); else lv_obj_clear_state(swChartThresh, LV_STATE_CHECKED);
    loadingFields = true;
    lv_textarea_set_text(taPlz, s.plz);
    loadingFields = false;
    updateSliderLabels();
}

// Lädt alle Karten, die keine ungespeicherten Änderungen haben. So überschreibt "Speichern"
// am Display keine Kalibrierung, die inzwischen über die Webseite geändert wurde.
void syncSettingsFields() {
    if (!(dirty & DIRTY_TANK)) loadTankFields();
    if (!(dirty & DIRTY_DISPLAY)) loadDisplayFields();
    shownRevision = settings::revision();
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
    kbHide();
    Settings c = settings::get();
    if (dirty & DIRTY_TANK) {  // nur übernehmen, was bearbeitet wurde (Felder zeigen ganze Zahlen)
        c.capacityL = atoi(lv_textarea_get_text(taTank));
        c.distFullMm = atoi(lv_textarea_get_text(taFull));
        c.distEmptyMm = atoi(lv_textarea_get_text(taEmpty));
        int ne = atoi(lv_textarea_get_text(taNoEcho));
        if (ne < settings::NO_ECHO_MIN || ne > settings::NO_ECHO_MAX) {
            toast(LV_SYMBOL_WARNING "  \"Kein Echo ab\": 500 bis 2000 mm");
            return;
        }
        c.noEchoMm = ne;
    }
    if (!settings::tankValid(c)) {
        toast(LV_SYMBOL_WARNING "  Ungültig: \"leer\" mind. 50 mm größer als \"voll\" und kleiner als \"kein Echo\", Tank 1–100.000 l");
        return;
    }
    const char *plz = lv_textarea_get_text(taPlz);
    if (strlen(plz) != 0 && strlen(plz) != 5) {
        toast(LV_SYMBOL_WARNING "  Postleitzahl: 5 Ziffern oder leer (nur Monatsprofil)");
        return;
    }
    bool plzChanged = strcmp(plz, c.plz) != 0;
    strlcpy(c.plz, plz, sizeof(c.plz));
    c.chartLiters = lv_obj_has_state(swChartLiters, LV_STATE_CHECKED);
    c.chartThresholds = lv_obj_has_state(swChartThresh, LV_STATE_CHECKED);
    c.blinkInIdle = lv_obj_has_state(swBlink, LV_STATE_CHECKED);
    c.warnPct = lv_slider_get_value(slWarn);
    c.critPct = min<int>(lv_slider_get_value(slCrit), c.warnPct);
    c.idleTimeoutS = lv_slider_get_value(slIdle) * 10;
    settings::get() = c;
    settings::save();
    level::measureNow();
    if (plzChanged) forecast::locationChanged();
    else forecast::requestRecalc();
    clearDirty();
    syncSettingsFields();
    updateChart();
    toast(storage::sdOk() ? LV_SYMBOL_OK "  Gespeichert" : LV_SYMBOL_OK "  Gespeichert (ohne SD-Karte nur intern)");
}

void discardSettings(lv_event_t *) {
    kbHide();
    clearDirty();
    syncSettingsFields();
}

void switchEvent(lv_event_t *) { markDirty(DIRTY_DISPLAY); }

void sliderEvent(lv_event_t *e) {
    if (lv_event_get_target(e) == slWarn && lv_slider_get_value(slCrit) > lv_slider_get_value(slWarn))
        lv_slider_set_value(slCrit, lv_slider_get_value(slWarn), LV_ANIM_OFF);
    if (lv_event_get_target(e) == slCrit && lv_slider_get_value(slCrit) > lv_slider_get_value(slWarn))
        lv_slider_set_value(slWarn, lv_slider_get_value(slCrit), LV_ANIM_OFF);
    updateSliderLabels();
    markDirty(DIRTY_DISPLAY);
}

// "Jetzt = VOLL/LEER" speichert sofort und aktualisiert nur das betroffene Feld;
// andere, noch nicht gespeicherte Eingaben bleiben erhalten.
void calibrated(bool ok, lv_obj_t *field, float value, const char *okText) {
    toast(ok ? okText : LV_SYMBOL_WARNING "  Nicht möglich (Sensorfehler oder unplausibel)");
    if (!ok) return;
    loadingFields = true;
    lv_textarea_set_text(field, String((int)value).c_str());
    loadingFields = false;
    shownRevision = settings::revision();
}

void calFull(lv_event_t *) {
    bool ok = level::calibrateFullNow();
    calibrated(ok, taFull, settings::get().distFullMm, LV_SYMBOL_OK "  Aktueller Abstand = VOLL");
}

void calEmpty(lv_event_t *) {
    bool ok = level::calibrateEmptyNow();
    calibrated(ok, taEmpty, settings::get().distEmptyMm, LV_SYMBOL_OK "  Aktueller Abstand = LEER");
}

void blinkTestCb(lv_event_t *) { power::warningPreview(10000); }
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
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_add_event_cb(sw, switchEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    return sw;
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
    lv_textarea_set_max_length(taTank, 6);  // bis 100.000 l
    taFull = labeledField(c, "Abstand bei VOLL (mm)", true);
    taEmpty = labeledField(c, "Abstand bei LEER (mm)", true);
    taNoEcho = labeledField(c, "Kein Echo ab (mm)", true);
    lv_obj_t *r = row(c);
    button(r, "Jetzt = VOLL", calFull);
    button(r, "Jetzt = LEER", calEmpty);
    lv_obj_t *calHint = label(c, &font_de_16, C_MUTED,
                              "Abstand Sensor bis Öloberfläche. \"Jetzt = …\" übernimmt den aktuellen Messwert.\n"
                              "Ab \"Kein Echo\" gilt ein Messwert als ungültig (Sensor sieht nichts, meldet ca. 2000 mm).");
    lv_obj_set_width(calHint, lv_pct(100));
    lv_label_set_long_mode(calHint, LV_LABEL_LONG_WRAP);

    c = card(tab, "Warnung & Ruhemodus");
    slWarn = slider(c, &lblWarn, 1, 50);
    slCrit = slider(c, &lblCrit, 1, 50);
    slIdle = slider(c, &lblIdle, 1, 60);  // x10 s
    swBlink = switchRow(c, "Warnung im Ruhemodus anzeigen (statt schwarzem Bildschirm)");
    r = row(c);
    button(r, "Vorschau (10 s)", blinkTestCb);
    button(r, "Ruhemodus jetzt", sleepCb);

    c = card(tab, "Verlauf & Prognose");
    swChartLiters = switchRow(c, "Diagramm in Litern statt Prozent");
    swChartThresh = switchRow(c, "Warn- und kritische Schwelle im Diagramm zeigen");
    taPlz = labeledField(c, "Postleitzahl für Wetterdaten", true);
    lblForecast = label(c, &font_de_16, C_MUTED, "");
    lv_obj_set_width(lblForecast, lv_pct(100));
    lv_label_set_long_mode(lblForecast, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(lblForecast, 4, 0);

    c = card(tab, "WLAN");
    wifiList = lv_obj_create(c);
    lv_obj_remove_style_all(wifiList);
    lv_obj_set_size(wifiList, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wifiList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(wifiList, 8, 0);
    button(c, LV_SYMBOL_PLUS "  Netzwerk hinzufügen", openWifiModal);
    rebuildWifiList();

    c = card(tab, "Info & Version");
    lblSysInfo = label(c, &font_de_20, C_MUTED, "");
    lv_obj_set_style_text_line_space(lblSysInfo, 6, 0);

    // Speichern-Leiste: schwebt am unteren Rand des Reiters (scrollt nicht mit) und
    // erscheint nur, solange es ungespeicherte Änderungen gibt.
    saveBar = lv_obj_create(tab);
    lv_obj_remove_style_all(saveBar);
    lv_obj_add_flag(saveBar, LV_OBJ_FLAG_FLOATING);
    lv_obj_add_flag(saveBar, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(saveBar, LCD_H_RES, SAVE_BAR_H);
    lv_obj_set_style_bg_color(saveBar, lv_color_hex(0x26304a), 0);
    lv_obj_set_style_bg_opa(saveBar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(saveBar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(saveBar, 2, 0);
    lv_obj_set_style_border_color(saveBar, C_WARN, 0);
    lv_obj_set_style_pad_hor(saveBar, 16, 0);
    lv_obj_set_flex_flow(saveBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(saveBar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(saveBar, 12, 0);
    lv_obj_t *hint = label(saveBar, &font_de_20, C_WARN, LV_SYMBOL_EDIT "  Ungespeicherte Änderungen");
    lv_obj_set_flex_grow(hint, 1);
    button(saveBar, "Verwerfen", discardSettings);
    button(saveBar, LV_SYMBOL_SAVE "  Speichern", saveSettings, lv_color_hex(0x2d6a3e));

    setSettingsPad(settingsBottomPad());
    syncSettingsFields();
}

void updateSysInfo() {
    char up[32];
    uint32_t s = millis() / 1000;
    snprintf(up, sizeof(up), "%lu T %02lu:%02lu", (unsigned long)(s / 86400), (unsigned long)(s / 3600 % 24),
             (unsigned long)(s / 60 % 60));
    String t = "Firmware " + sysinfo::versionText() + "\n";
    t += "WLAN: " + (net::connected() ? net::ssid() + " (" + String(net::rssi()) + " dBm)" : String("nicht verbunden")) + "\n";
    t += "Adresse: http://" + net::ip() + "  ·  http://" + String(HOSTNAME) + ".local\n";
    t += "SD-Karte: " + (storage::sdOk() ? fmtNum(storage::sdFreeBytes() / 1048576.0, 0) + " MB frei" : String("nicht gefunden")) + "\n";
    t += "Verlaufswerte: " + String((unsigned)storage::historyCount()) + "  ·  Laufzeit " + up + "\n";
    t += "Freier Speicher: " + String(ESP.getFreeHeap() / 1024) + " kB intern, " + String(ESP.getFreePsram() / 1024) + " kB PSRAM\n";
    t += String("Letzter Neustart: ") + sysinfo::resetReason() + "\n";
    t += "Starts seit Update: " + String(sysinfo::bootCount()) + ", davon Abstürze: " + String(sysinfo::crashCount()) + "\n";
    t += String("Update über WLAN: ") + (ota::enabled() ? "bereit (http://" HOSTNAME "/update)" : "aus, Zeile OTA;Passwort in wifi.txt fehlt");
    setText(lblSysInfo, t);
    String fc = forecast::statusText();
    float tNow, tMin, tMax;
    if (forecast::weatherNow(tNow, tMin, tMax)) {
        fc += "\nAußen";
        if (!isnan(tNow)) fc += " " + fmtNum(tNow, 1) + " °C";
        if (!isnan(tMin) && !isnan(tMax)) fc += ", heute " + fmtNum(tMin, 0) + " bis " + fmtNum(tMax, 0) + " °C";
    }
    setText(lblForecast, fc + "\nOhne PLZ oder Internet rechnet die Prognose mit einem Monatsprofil.");
}

// ---------- WLAN-Dialog ----------
void closeWifiModal(lv_event_t * = nullptr) {
    if (!wifiModal) return;
    kbHide();
    lv_obj_del(wifiModal);
    wifiModal = nullptr;
    scanRetryAt = 0;
    net::setPaused(false);
}

void scanItemCb(lv_event_t *e) {
    lv_obj_t *btn = lv_event_get_target(e);
    lv_textarea_set_text(taSsid, lv_list_get_btn_text(scanList, btn));
    lv_obj_add_state(taPass, LV_STATE_FOCUSED);
    lv_event_send(taPass, LV_EVENT_FOCUSED, nullptr);
}

void scanCb(lv_event_t * = nullptr) {
    lv_obj_clean(scanList);
    if (net::startScan()) {
        lv_label_set_text(lblScan, "Suche…");
        scanRetryAt = 0;
    } else {  // WLAN-Modul noch beschäftigt: gleich noch einmal
        lv_label_set_text(lblScan, "Suche wird vorbereitet…");
        scanRetryAt = millis() + 2000;
    }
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
    net::setPaused(true);  // keine Verbindungsversuche, solange der Dialog offen ist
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
    if (scanRetryAt) {
        if ((int32_t)(millis() - scanRetryAt) >= 0) scanCb();
        return;
    }
    int n = net::scanResult();
    if (n == -2 && lv_obj_get_child_cnt(scanList) == 0) {  // Scan fehlgeschlagen: neu versuchen
        lv_label_set_text(lblScan, "Suche fehlgeschlagen, neuer Versuch…");
        scanRetryAt = millis() + 2000;
        return;
    }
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
    lv_obj_align(idleState, LV_ALIGN_CENTER, 0, 40);
    idleInfo = label(scrIdle, &font_de_28, C_TEXT, "");
    lv_obj_set_style_text_align(idleInfo, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(idleInfo, LV_ALIGN_CENTER, 0, 120);
    idleClock = label(scrIdle, &font_de_28, C_MUTED, "");
    lv_obj_align(idleClock, LV_ALIGN_BOTTOM_MID, 0, -30);
}

void updateIdle() {
    const Reading &r = level::current();
    LevelState st = level::state();
    setText(idlePct, r.valid ? fmtNum(r.pct, 0) + " %" : String("-- %"));
    lv_color_t col = st == LevelState::Ok ? C_OK : st == LevelState::Unknown ? C_MUTED : C_CRIT;  // Warnungen rot
    setTextColor(idlePct, col);
    setText(idleState, stateLine(st));
    setTextColor(idleState, col);
    // Restlaufzeit: Prognose (Gradtage) oder einfache Hochrechnung aus dem 7-Tage-Mittel
    String info;
    if (r.valid) {
        const forecast::Result &f = forecast::current();
        float avg = storage::avgPerDay(7);
        int days = f.valid ? f.daysToEmpty : (avg > 0 ? (int)(r.liters / avg) : -1);
        if (days > 0) info = "Reicht noch ca. " + String(days) + " Tage";
        else if (f.valid && days < 0 && !f.critReached) info = "Reicht noch über 2 Jahre";
        // Hinweis, solange die Schätzung auf wenigen Tagen beruht
        size_t hc = storage::historyCount();
        int dataDays = hc >= 2 ? (int)((storage::historyAt(hc - 1).t - storage::historyAt(0).t) / 86400) : 0;
        if (info.length() && dataDays < 30)
            info += "\n(Schätzung aus erst " + String(dataDays) + (dataDays == 1 ? " Tag" : " Tagen") + " Messdaten)";
        else if (!info.length()) info = "Noch zu wenig Messdaten für eine Schätzung";
    }
    setText(idleInfo, info);
    setTextColor(idleInfo, col);
    lv_obj_align(idlePct, LV_ALIGN_CENTER, 0, -80);
    lv_obj_align(idleState, LV_ALIGN_CENTER, 0, 40);
    lv_obj_align(idleInfo, LV_ALIGN_CENTER, 0, 125);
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
        setText(lblClock, buf);
        setText(idleClock, buf);
    } else {
        setText(lblClock, "Uhrzeit wird gesucht…");
    }
    if (net::connected()) {
        setText(lblWifi, String(LV_SYMBOL_WIFI " ") + net::ssid());
        int q = net::rssi();
        setTextColor(lblWifi, q > -67 ? C_OK : q > -80 ? C_WARN : C_CRIT);
    } else {
        setText(lblWifi, LV_SYMBOL_WIFI " offline");
        setTextColor(lblWifi, C_MUTED);
    }
    float tNow, tMin, tMax;
    if (forecast::weatherNow(tNow, tMin, tMax) && !isnan(tNow)) setText(lblWeather, "Außen " + fmtNum(tNow, 1) + " °C");
    else setText(lblWeather, "");
    setTextColor(lblSd, storage::sdOk() ? C_OK : C_CRIT);
    LevelState st = level::state();
    setTextColor(lblSensor, st == LevelState::SensorError ? C_CRIT : st == LevelState::Unknown ? C_MUTED : C_OK);
    lv_obj_align_to(lblSd, lblWifi, LV_ALIGN_OUT_LEFT_MID, -18, 0);
    lv_obj_align_to(lblSensor, lblSd, LV_ALIGN_OUT_LEFT_MID, -18, 0);
}

void tabChanged(lv_event_t *e) {
    kbHide();
    uint16_t tab = lv_tabview_get_tab_act(lv_event_get_target(e));
    if (tab == 1) updateChart();
    if (tab == TAB_SETTINGS) {
        syncSettingsFields();
        updateSysInfo();
    }
}
}  // namespace

namespace ui {
void begin() {
    scrMain = lv_scr_act();
    lv_obj_set_style_bg_color(scrMain, C_BG, 0);
    lv_obj_clear_flag(scrMain, LV_OBJ_FLAG_SCROLLABLE);
    buildStatusBar(scrMain);

    lv_obj_t *tv = tabview = lv_tabview_create(scrMain, LV_DIR_BOTTOM, TAB_H);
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
    if (lv_tabview_get_tab_act(tabview) == TAB_SETTINGS) {
        // Änderung über die Webseite: nicht bearbeitete Felder nachladen
        if (settings::revision() != shownRevision) syncSettingsFields();
        if (now - lastInfo > 2000) { lastInfo = now; updateSysInfo(); }
    }
    if (now - lastChart > 60000) { lastChart = now; updateChart(); }
}

void showUpdate(int pct, const char *text) {
    if (!updateBox) {
        updateBox = lv_obj_create(lv_layer_top());
        lv_obj_set_size(updateBox, 520, 170);
        lv_obj_center(updateBox);
        lv_obj_set_style_bg_color(updateBox, C_CARD, 0);
        lv_obj_set_style_border_color(updateBox, C_WARN, 0);
        lv_obj_set_style_border_width(updateBox, 2, 0);
        lv_obj_set_style_radius(updateBox, 16, 0);
        lv_obj_clear_flag(updateBox, LV_OBJ_FLAG_SCROLLABLE);
        updateLbl = label(updateBox, &font_de_20, C_TEXT, "");
        lv_obj_set_style_text_align(updateLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(updateLbl, LV_ALIGN_TOP_MID, 0, 10);
        updateBar = lv_bar_create(updateBox);
        lv_obj_set_size(updateBar, 440, 24);
        lv_obj_align(updateBar, LV_ALIGN_BOTTOM_MID, 0, -16);
        lv_bar_set_range(updateBar, 0, 100);
    }
    if (pct < 0) {
        setText(updateLbl, String(LV_SYMBOL_WARNING "  ") + text);
        setTextColor(updateLbl, C_CRIT);
        lv_obj_del_delayed(updateBox, 8000);
        updateBox = nullptr;  // nächstes Update baut die Anzeige neu auf
    } else {
        setText(updateLbl, String(LV_SYMBOL_DOWNLOAD "  ") + text + "\n" + String(pct) + " %  ·  bitte nicht ausschalten");
        lv_bar_set_value(updateBar, pct, LV_ANIM_OFF);
    }
    lv_refr_now(nullptr);  // Update blockiert die Hauptschleife, daher sofort zeichnen
}

void setBlank(bool blank) {
    if (!blankObj) {
        // eigene Ebene über allem (auch über Tastatur und Dialogen), fängt keine Berührungen ab
        blankObj = lv_obj_create(lv_layer_sys());
        lv_obj_remove_style_all(blankObj);
        lv_obj_set_size(blankObj, LCD_H_RES, LCD_V_RES);
        lv_obj_set_style_bg_color(blankObj, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(blankObj, LV_OPA_COVER, 0);
        lv_obj_clear_flag(blankObj, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(blankObj, LV_OBJ_FLAG_HIDDEN);
    }
    if (blank == !lv_obj_has_flag(blankObj, LV_OBJ_FLAG_HIDDEN)) return;
    if (blank) lv_obj_clear_flag(blankObj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(blankObj, LV_OBJ_FLAG_HIDDEN);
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
