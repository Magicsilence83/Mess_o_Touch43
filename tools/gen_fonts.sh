#!/usr/bin/env bash
# Erzeugt die Schriften in src/ui/fonts neu (Montserrat mit deutschen Umlauten + LVGL-Symbole).
# Nur nötig, wenn weitere Zeichen oder Größen gebraucht werden.
# Voraussetzung: Node.js; einmal "pio run" ausgeführt (dann liegt LVGL unter .pio/libdeps).
set -euo pipefail
cd "$(dirname "$0")/.."
FONTDIR=.pio/libdeps/waveshare_s3_lcd43/lvgl/scripts/built_in_font
OUT=src/ui/fonts
CONV="npx -y lv_font_conv@1.5.2"
# LVGL-Symbole (LV_SYMBOL_WIFI, LV_SYMBOL_SETTINGS, ...), Liste aus built_in_font_gen.py
SYMS="61441,61448,61451,61452,61453,61457,61459,61461,61465,61468,61473,61478,61479,61480,61502,61507,61512,61515,61516,61517,61521,61522,61523,61524,61543,61544,61550,61552,61553,61556,61559,61560,61561,61563,61587,61589,61636,61637,61639,61641,61664,61671,61674,61683,61724,61732,61787,61931,62016,62017,62018,62019,62020,62087,62099,62212,62189,62810,63426,63650"
# Latin-1 (ä ö ü ß ° Ø …) + Gedankenstrich, Auslassungspunkte, Euro
LATIN="0x20-0x7F,0xA0-0xFF,0x2013,0x2026,0x20AC"
for s in 16 20 28 48; do
  $CONV --bpp 4 --size $s --no-compress --font $FONTDIR/Montserrat-Medium.ttf -r $LATIN \
        --font $FONTDIR/FontAwesome5-Solid+Brands+Regular.woff -r $SYMS \
        --format lvgl --lv-include lvgl.h --force-fast-kern-format -o $OUT/font_de_$s.c
done
# Große Ziffern für die Prozentanzeige: nur " %,-./0-9"
$CONV --bpp 4 --size 128 --no-compress --font $FONTDIR/Montserrat-Medium.ttf -r 0x20,0x25,0x2C-0x39 \
      --format lvgl --lv-include lvgl.h -o $OUT/font_num_128.c
