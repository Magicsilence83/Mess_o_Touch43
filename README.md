# Mess-o Touch 4.3 – Heizöl-Füllstand mit Touchdisplay

Eigenständige Variante von **Mess-o V6** für das
**Waveshare ESP32-S3-Touch-LCD-4.3** (800 × 480 Pixel, kapazitiver 5-Punkt-Touch GT911,
ESP32-S3 mit 8 MB Flash und 8 MB PSRAM).

Sie misst wie V6 den Heizölstand mit einem TOF10120-Lasersensor, protokolliert stündlich auf
SD-Karte und stellt alles im Heimnetz als Webseite bereit. Statt des kleinen OLEDs gibt es eine
große Touch-Oberfläche. **Taster und LED entfallen:** Tippen weckt das Display, und bei
niedrigem Füllstand **blinkt das Display im Ruhemodus**.

| Übersicht | Warnung | Ruhemodus (blinkt) |
|---|---|---|
| ![Übersicht](docs/screenshots/uebersicht.png) | ![Warnung](docs/screenshots/uebersicht_warnung.png) | ![Ruhemodus](docs/screenshots/ruhemodus.png) |

| Verlauf | Einstellungen | Ruhemodus-Einstellungen |
|---|---|---|
| ![Verlauf](docs/screenshots/verlauf.png) | ![Einstellungen](docs/screenshots/einstellungen_tank.png) | ![Ruhemodus-Einstellungen](docs/screenshots/einstellungen_ruhemodus.png) |

*(Die Bilder stammen aus einer PC-Simulation der Oberfläche mit Beispielwerten.)*

---

## Inhalt

1. [Was das Gerät kann](#1-was-das-gerät-kann)
2. [Hardware und Anschluss](#2-hardware-und-anschluss)
3. [Einrichtung Schritt für Schritt](#3-einrichtung-schritt-für-schritt)
4. [Bedienung am Display](#4-bedienung-am-display)
5. [Weboberfläche und Schnittstelle](#5-weboberfläche-und-schnittstelle)
6. [Dateien auf der SD-Karte](#6-dateien-auf-der-sd-karte)
7. [Aufbau des Codes](#7-aufbau-des-codes)
8. [Typische Änderungen](#8-typische-änderungen)
9. [Fehlersuche](#9-fehlersuche)
10. [Unterschiede zu V6](#10-unterschiede-zu-v6)

---

## 1. Was das Gerät kann

**Wie V6**
- Messung alle 5 Sekunden: 5 Einzelmessungen, davon der **Median** (robust gegen Ausreißer).
- Werte außerhalb 10–2000 mm oder fehlende Antworten gelten als **Sensorfehler** und werden
  weder angezeigt noch gespeichert.
- Umrechnung (linear): `Prozent = (leer − Messwert) / (leer − voll) × 100`, begrenzt auf 0–100 %,
  `Liter = Tankinhalt × Prozent / 100`.
- Kalibrierung `voll`, `leer`, `Tankinhalt` mit Plausibilitätsprüfung
  (leer muss mindestens 50 mm größer als voll sein). Gespeichert in `config.csv`.
- Stündlicher Eintrag in `measurements.csv` (erster Eintrag, sobald die Uhrzeit per NTP bekannt
  ist), Zeitstempel in deutscher Ortszeit mit Sommerzeit.
- Webserver unter `http://oeltank.local` mit derselben JSON-Schnittstelle wie V6.
- Mehrere WLANs, automatische Neuverbindung, ohne das Gerät zu blockieren.

**Neu in der Touch-Variante**
- Große Anzeige: Tankgrafik, Prozent, Liter, Status, Verbrauch pro Tag und geschätzte Reichweite.
- **Verlauf** als Diagramm über 24 h, 7, 30 oder 90 Tage (aus `measurements.csv`).
- **Statusleiste** mit Datum/Uhrzeit, WLAN-Name und -Stärke, SD-Karte, Sensorzustand.
- **Einstellungen am Touchscreen:** Kalibrierung (auch „aktueller Abstand = voll/leer“),
  Warnschwellen, Ruhemodus-Zeit, Blinken an/aus, WLAN suchen und Passwort eingeben.
- **Ruhemodus statt Taster/LED** (Details in [Abschnitt 4](#4-bedienung-am-display)).
- Webseite zusätzlich mit Verlaufsdiagramm und Verbrauchsangabe.

---

## 2. Hardware und Anschluss

| Bauteil | Hinweis |
|---|---|
| Waveshare ESP32-S3-Touch-LCD-4.3 | Display, Touch, SD-Slot und IO-Expander sind auf dem Board |
| TOF10120 Laser-Distanzsensor | I2C, Adresse 0x52, Messbereich ca. 100–1800 mm |
| microSD-Karte (FAT32) | im Slot des Boards |
| Netzteil 5 V, mind. 1 A | über USB-C |

**TOF10120 anschließen** – an den I2C-Stecker des Boards (mit „I2C“ beschriftet):

| TOF10120 | Board |
|---|---|
| VCC (rot) | 3V3 |
| GND (schwarz) | GND |
| SDA (gelb/blau) | SDA (GPIO 8) |
| SCL (weiß/grün) | SCL (GPIO 9) |

Der Sensor teilt sich den I2C-Bus mit dem Touch-Controller (0x5D) und dem IO-Expander
(0x24/0x38); die Adressen überschneiden sich nicht. Der Bus läuft mit 100 kHz, damit auch ein
etwas längeres Kabel zum Tank zuverlässig funktioniert. Pinbelegung des Sensors: siehe
[docs](docs).

> **Hinweis:** Die Kabelfarben des TOF10120 unterscheiden sich je nach Händler. Bitte nach dem
> Aufdruck auf der Platine gehen.

Die übrigen Pins (Display, SD-Karte) sind fest auf dem Board verdrahtet und stehen in
[`src/board/board.h`](src/board/board.h). Sie stammen aus dem Waveshare-Beispiel.

---

## 3. Einrichtung Schritt für Schritt

### 3.1 Software installieren
1. **Visual Studio Code** installieren.
2. In VS Code die Erweiterung **PlatformIO IDE** installieren.
3. Diesen Ordner in VS Code öffnen (*Datei → Ordner öffnen*). PlatformIO lädt beim ersten Build
   alles Nötige herunter (Plattform „pioarduino“ mit Arduino-ESP32 3.x, LVGL 8.3). Das dauert
   beim ersten Mal einige Minuten.

### 3.2 WLAN eintragen (optional)
- Entweder `include/secrets.example.h` nach `include/secrets.h` kopieren und die Netzwerke
  eintragen. Das Format ist dasselbe wie in V6, **deine V6-`secrets.h` kann also direkt kopiert
  werden**. Die Datei wird nicht ins Repository hochgeladen.
- Oder später am Touchscreen unter *Einstellungen → WLAN → Netzwerk hinzufügen*.

Die Netzwerke landen im internen Speicher (NVS) und bleiben auch nach einem Firmware-Update
erhalten.

### 3.3 Bauen und flashen
1. Board per USB-C an den PC anschließen.
2. In der PlatformIO-Leiste unten auf **→ (Upload)** klicken, oder im Terminal:
   ```
   pio run -t upload
   pio device monitor
   ```
3. Im seriellen Monitor (115200 Baud) erscheinen Meldungen wie
   `[SD] SD-Karte bereit`, `[TOUCH] GT911 an 0x5D`, `[WLAN] Verbunden mit …`.

### 3.4 SD-Karte
FAT32-formatierte Karte einstecken. Eine vorhandene Karte aus V5/V6 kann weiterverwendet
werden: `config.csv` und `measurements.csv` werden übernommen, der Verlauf ist sofort sichtbar.
Optional eine eigene `index.html` ins Hauptverzeichnis legen (siehe [Abschnitt 5](#5-weboberfläche-und-schnittstelle)).

### 3.5 Kalibrieren
Am einfachsten am Display unter *Einstellungen → Tank & Kalibrierung*:
- Tankinhalt in Litern eintragen.
- Abstand bei vollem und leerem Tank in mm eintragen, **oder** bei vollem Tank (direkt nach dem
  Befüllen) auf **„Jetzt = VOLL“** tippen.
- **Speichern** tippen.

Alternativ über die Webseite unter *Kalibrierung* (wie bei V6).

---

## 4. Bedienung am Display

### Reiter
- **Übersicht:** Tankgrafik (orange Linie = Warnschwelle), Prozent, Liter, Status,
  Ø-Verbrauch der letzten 7 Tage, geschätzte Reichweite, Verbrauch der letzten 24 h, Sensorabstand.
- **Verlauf:** Diagramm mit Zeitraum-Auswahl; darunter Verbrauch sowie Minimum und Maximum im Zeitraum.
- **Einstellungen:** Kalibrierung, Warnung & Ruhemodus, WLAN, Info (IP-Adresse, SD-Speicher,
  Laufzeit, freier Speicher).

### Ruhemodus (ersetzt Taster und LED aus V6)

| Situation | V6 | Touch-Variante |
|---|---|---|
| Anzeige einschalten | Taster drücken | aufs Display tippen |
| Anzeige an nach Start/Bedienung | 30 s | einstellbar (10–600 s, Standard 30 s) |
| Füllstand unter Warnschwelle (Standard 10 %) | LED blinkt langsam | Display blinkt langsam (0,5 s) |
| Füllstand unter kritischer Schwelle (Standard 5 %) | LED blinkt schnell | Display blinkt schnell (0,25 s) |
| Sensorfehler | LED aus | Display bleibt aus |

- Im Ruhemodus wird die Hintergrundbeleuchtung abgeschaltet. Bei niedrigem Füllstand schaltet
  sie im Takt ein und aus und zeigt dabei groß den Füllstand und „Füllstand niedrig“ bzw.
  „Bitte nachfüllen!“ an.
- **Der erste Tipp weckt nur** das Display und löst keine Schaltfläche aus.
- *Blinktest (10 s)* zeigt das Blinken zur Probe, *Ruhemodus jetzt* schaltet sofort ab.
- Das Blinken lässt sich in den Einstellungen abschalten.

> Die Beleuchtung dieses Boards kann nur ein- und ausgeschaltet, aber nicht gedimmt werden
> (sie hängt am IO-Expander, nicht an einem PWM-Pin). Daher „blinkt“ das Display durch
> Ein- und Ausschalten.

---

## 5. Weboberfläche und Schnittstelle

Erreichbar unter `http://oeltank.local` oder über die IP-Adresse (steht unter *Einstellungen → Info*).

| Pfad | Methode | Beschreibung |
|---|---|---|
| `/` | GET | Webseite (eine `index.html` auf der SD-Karte hat Vorrang) |
| `/api/status` | GET | aktueller Zustand als JSON (Felder wie V6, plus Ergänzungen) |
| `/api/config` | POST | Kalibrierung setzen: `full`, `empty`, `capacity` |
| `/api/history?hours=168` | GET | Verlauf als JSON `[[Unix-Zeit, Prozent, Liter], …]` |
| `/measurements.csv` | GET | Messwerte herunterladen |

Beispiel `/api/status`:
```json
{"version":"T1.0","valid":true,"distance":812,"percent":48.5,"liters":2134,
 "capacity":4400,"distFull":400,"distEmpty":1200,"time":"27.11.2026 14:05:00",
 "rssi":-61,"sd":true,"uptime":3600,
 "state":"Füllstand OK","warnPct":10,"critPct":5,"avgPerDay":12.40}
```

Die Webseite wird nur an einer Stelle gepflegt: **`4SD/index.html`**. Beim Build erzeugt
`tools/embed_html.py` daraus automatisch `include/web_page.h` (wie in V6).

> Die Kalibrierung ist ohne Passwort aus dem Heimnetz änderbar. Das Gerät nicht ins Internet freigeben.

---

## 6. Dateien auf der SD-Karte

**config.csv** – voll (mm), leer (mm), Tankinhalt (l). Alte Dateien mit nur zwei Werten werden gelesen.
```
400.0,1200.0,4400.0
```
Beim Start hat `config.csv` Vorrang. Zusätzlich liegt eine Kopie im internen Speicher, damit das
Gerät auch ohne SD-Karte richtig rechnet.

**measurements.csv** – eine Zeile pro Stunde, identisch zu V6:
```
Datum,Messwert,Prozentwert,Restmenge
2026-11-27 14:00,812,48.5,2134
```
Beim Start werden die letzten 90 Tage für das Diagramm eingelesen.

**index.html** (optional) – ersetzt die eingebaute Webseite.

---

## 7. Aufbau des Codes

```
platformio.ini              Board, Plattform, Bibliotheken
include/
  lv_conf.h                 LVGL-Konfiguration (Farbtiefe, Schriften, Widgets)
  secrets.example.h         Vorlage für WLAN-Zugangsdaten
4SD/index.html              Webseite (wird in die Firmware eingebettet)
tools/
  embed_html.py             erzeugt include/web_page.h beim Build
  gen_fonts.sh              erzeugt die Schriften neu (nur bei Bedarf)
src/
  main.cpp                  setup() und loop(): ruft nur die Module auf
  board/                    alles, was nur mit DIESEM Board zu tun hat
    board.h                 sämtliche Pins und Display-Timings an einer Stelle
    ch422g.*                IO-Expander (Hintergrundbeleuchtung, Touch-Reset, SD-CS)
    touch_gt911.*           Touch-Controller
    display.*               RGB-Panel + Anbindung an LVGL
  sensor/TOF10120.*         Sensortreiber (unverändert aus V6)
  app/                      die eigentliche Logik, unabhängig vom Display
    settings.*              Kalibrierung und Einstellungen (NVS + config.csv)
    level.*                 Messung, Umrechnung, Zustand (OK/Warnung/Kritisch/Fehler)
    storage.*               SD-Karte, measurements.csv, Verlauf im Speicher, Verbrauch
    net.*                   WLAN (mehrere Netze), NTP-Zeit, mDNS
    web.*                   Webserver und JSON-Schnittstelle
    power.*                 Ruhemodus, Aufwecken per Touch, Blinken
  ui/
    ui.*                    komplette Touch-Oberfläche (LVGL)
    fonts/                  Schriften mit Umlauten (generiert)
```

**Ablauf:** `loop()` ruft nacheinander `level::loop()` (alle 5 s messen), `storage::loop()`
(stündlich speichern), `net::loop()`, `web::loop()`, `power::loop()`, `ui::loop()` (Anzeige
alle 0,5 s aktualisieren) und `display::loop()` (LVGL zeichnet) auf. Alles läuft in einer
Schleife ohne zusätzliche Tasks, dadurch gibt es keine Probleme mit gleichzeitigen Zugriffen.

**Regel für Änderungen:** Die Oberfläche (`ui/`) liest Werte nur über die Funktionen der
`app/`-Module. Die `app/`-Module wissen nichts über das Display. Wer z. B. die Berechnung ändert,
muss nur `level.cpp` anfassen.

---

## 8. Typische Änderungen

| Ich möchte … | Datei | Stelle |
|---|---|---|
| andere Blinkgeschwindigkeit | `src/app/power.cpp` | `BLINK_CRIT_MS`, `BLINK_WARN_MS` |
| anderes Messintervall | `src/app/level.cpp` | `MEASURE_INTERVAL_MS` |
| anderes Speicherintervall | `src/app/storage.cpp` | `LOG_INTERVAL_MS` |
| längeren Verlauf im Diagramm | `src/app/storage.cpp` | `HISTORY_MAX` |
| anderen Hostnamen | `src/app/settings.h` | `HOSTNAME` |
| Farben der Oberfläche | `src/ui/ui.cpp` | Abschnitt „Farben“ oben |
| Texte der Oberfläche | `src/ui/ui.cpp` | in der jeweiligen `build…()`-Funktion |
| Webseite anpassen | `4SD/index.html` | wird beim nächsten Build eingebettet |
| Touch gespiegelt/verdreht | `src/board/board.h` | `TOUCH_SWAP_XY`, `TOUCH_MIRROR_X/Y` |
| Bild flackert/verschiebt sich | `src/board/board.h` | `LCD_PCLK_HZ` verringern (z. B. 14 MHz) |
| liegender Zylindertank | `src/app/level.cpp` | in `measureNow()` statt linear eine Peiltabelle verwenden |

Firmware-Version in `src/app/settings.h` (`FW_VERSION`) bei Änderungen hochzählen.

---

## 9. Fehlersuche

| Anzeige / Meldung | Ursache und Abhilfe |
|---|---|
| Statusleiste: Auge rot, „Sensorfehler“ | TOF10120 nicht angeschlossen, SDA/SCL vertauscht oder Abstand außerhalb 10–2000 mm |
| Statusleiste: SD-Symbol rot | keine Karte oder nicht FAT32 formatiert; Messwerte werden dann nicht gespeichert |
| „Uhrzeit wird gesucht…“ | kein WLAN oder kein Internet; ohne Uhrzeit wird nichts protokolliert |
| `[TOUCH] GT911 nicht gefunden` | Board kurz stromlos machen; meldet sich der Touch an 0x14 statt 0x5D, ist das ebenfalls in Ordnung |
| Touch reagiert an falscher Stelle | `TOUCH_MIRROR_X/Y` bzw. `TOUCH_SWAP_XY` in `board.h` |
| Bild wandert oder flackert bei WLAN-Verkehr | `LCD_PCLK_HZ` in `board.h` verringern |
| Upload schlägt fehl | BOOT-Taste halten, RESET kurz drücken, BOOT loslassen, erneut hochladen |

---

## 10. Unterschiede zu V6

| | Mess-o V6 | Mess-o Touch 4.3 |
|---|---|---|
| Controller | ESP8266 (NodeMCU) | ESP32-S3 (Waveshare 4.3") |
| Anzeige | OLED 128×64 | Touch-LCD 800×480 |
| Bedienung | Taster | Touch |
| Warnung | LED | blinkendes Display im Ruhemodus |
| Kalibrierung | Webseite | Webseite **und** Touchscreen |
| WLAN-Daten | nur `secrets.h` | `secrets.h` und/oder Touchscreen |
| Warnschwellen | fest 10 % / 5 % | einstellbar, Standard 10 % / 5 % |
| Verlauf | nur CSV-Download | Diagramm am Display und auf der Webseite |
| Webserver | ESPAsyncWebServer | `WebServer` aus dem Arduino-Core (keine Zusatzbibliothek) |

Beide Projekte sind vollständig getrennt; dieses Repository enthält keinen Code-Verweis auf V6.
