# Mess-o Touch 4.3 – Heizöl-Füllstand mit Touchdisplay

Eigenständige Variante von **Mess-o V6** für das
**Waveshare ESP32-S3-Touch-LCD-4.3** (800 × 480 Pixel, kapazitiver 5-Punkt-Touch GT911,
ESP32-S3 mit 8 MB Flash und 8 MB PSRAM).

Sie misst wie V6 den Heizölstand mit einem TOF10120-Lasersensor, protokolliert stündlich auf
SD-Karte und stellt alles im Heimnetz als Webseite bereit. Statt des kleinen OLEDs gibt es eine
große Touch-Oberfläche. **Taster und LED entfallen:** Tippen weckt das Display, und bei
niedrigem Füllstand **zeigt der Ruhemodus eine rote Warnung** mit Restlaufzeit.

| Übersicht | Warnung | Ruhemodus (Warnung) |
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
- Stündlicher Eintrag in `measurements.csv` zur vollen Stunde (fehlt nach einem Neustart der
  Eintrag der laufenden Stunde, wird er nachgeholt, sobald die Uhrzeit per NTP bekannt ist),
  Zeitstempel in deutscher Ortszeit mit Sommerzeit.
- Webserver unter `http://oeltank.local` mit derselben JSON-Schnittstelle wie V6.
- Mehrere WLANs, automatische Neuverbindung, ohne das Gerät zu blockieren.

**Neu in der Touch-Variante**
- Große Anzeige: Tankgrafik, Prozent, Liter, Status, Verbrauch pro Tag und **Prognose**, wann
  Warnschwelle und leerer Tank erreicht werden.
- **Verlauf** als Diagramm über 24 h, 7, 30 oder 90 Tage (aus `measurements.csv`) und eine
  Prognose-Ansicht (30 Tage zurück, 90 Tage voraus). Achse wahlweise in Prozent oder Litern,
  Warn- und kritische Schwelle als gestrichelte Linien.
- **Verbrauchsprognose für eine reine Heizanlage** (siehe [Abschnitt 4](#prognose)): rechnet mit
  der Außentemperatur statt linear, nutzt Wetterdaten für die eingestellte Postleitzahl und
  ohne Internet ein Monatsprofil.
- **Statusleiste** mit Datum/Uhrzeit, WLAN-Name und -Stärke, SD-Karte, Sensorzustand.
- **Einstellungen am Touchscreen:** Kalibrierung (auch „aktueller Abstand = voll/leer“),
  Warnschwellen, Ruhemodus-Zeit, Warnanzeige an/aus, WLAN suchen und Passwort eingeben.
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
- Oder eine Datei **`wifi.txt`** auf die SD-Karte legen (siehe [Abschnitt 6](#6-dateien-auf-der-sd-karte)).
  Ein geändertes Passwort trägst du dort ein und startest das Gerät neu, ohne neu zu flashen.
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

**Ohne eigene Build-Umgebung:** GitHub baut die Firmware bei jedem Push automatisch
(Reiter **Actions** → Lauf „Firmware bauen“ → unten unter *Artifacts*
`mess-o-touch43-firmware` herunterladen). Darin liegt `mess-o-touch43-factory.bin`, das komplette
Abbild für ein leeres Board:
```
esptool --chip esp32s3 write-flash 0x0 mess-o-touch43-factory.bin
```
Ohne eigene `include/secrets.h` enthält diese Firmware keine WLAN-Daten; das WLAN wird dann am
Touchscreen eingerichtet.

### 3.4 Updates über WLAN (OTA)
Nach dem ersten Flashen per Kabel geht jedes weitere Update ohne Kabel. Voraussetzung ist eine
Zeile `OTA;Passwort` in der `wifi.txt` (siehe [Abschnitt 6](#6-dateien-auf-der-sd-karte)). Ohne
diese Zeile sind Updates über WLAN gesperrt. Das Passwort wird im internen Speicher gemerkt und
gilt auch ohne SD-Karte weiter.

**Über die Webseite:** `http://oeltank.local/update` öffnen (oder unten auf der Startseite
„Firmware-Update“), die **`firmware.bin`** aus dem GitHub-Download wählen (nicht die
`factory.bin`), Passwort eingeben, „Hochladen und installieren“. Das Display zeigt den
Fortschritt, danach startet das Gerät neu. Ist die Datei beschädigt, bleibt die alte Firmware
aktiv (zwei Programmbereiche im Flash).

**Aus VS Code:** `local_ota.ini.example` als `local_ota.ini` speichern und das Passwort eintragen.
Danach lädt **→ (Upload)** die Firmware über WLAN statt über USB hoch. Die Datei ist von Git
ausgeschlossen. Zum Flashen per Kabel die Datei umbenennen.

> Das Passwort wird im Heimnetz unverschlüsselt (HTTP) übertragen. Das Gerät deshalb nicht ins
> Internet freigeben. Nach einem falschen Passwort ist das Update 3 Sekunden gesperrt.

### 3.5 SD-Karte
FAT32-formatierte Karte einstecken. Eine vorhandene Karte aus V5/V6 kann weiterverwendet
werden: `config.csv` und `measurements.csv` werden übernommen, der Verlauf ist sofort sichtbar.
Optional eine eigene `index.html` ins Hauptverzeichnis legen (siehe [Abschnitt 5](#5-weboberfläche-und-schnittstelle)).

### 3.6 Kalibrieren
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
- **Verlauf:** Diagramm mit Zeitraum-Auswahl; darunter Verbrauch sowie Minimum und Maximum im
  Zeitraum. *Prognose* zeigt zusätzlich den erwarteten Verlauf als blaue Linie.
- **Einstellungen:** Kalibrierung, Warnung & Ruhemodus, Verlauf & Prognose (Liter/Prozent,
  Schwellenlinien, Postleitzahl), WLAN, Info (IP-Adresse, SD-Speicher, Laufzeit, freier Speicher).

### Ruhemodus (ersetzt Taster und LED aus V6)

| Situation | V6 | Touch-Variante |
|---|---|---|
| Anzeige einschalten | Taster drücken | aufs Display tippen |
| Anzeige an nach Start/Bedienung | 30 s | einstellbar (10–600 s, Standard 30 s) |
| Füllstand unter Warnschwelle (Standard 10 %) | LED blinkt langsam | rote Meldung bleibt stehen |
| Füllstand unter kritischer Schwelle (Standard 5 %) | LED blinkt schnell | rote Meldung bleibt stehen |
| Sensorfehler | LED aus | rote Meldung „Sensorfehler“ bzw. „Sensor: kein Echo“ |

- Im Ruhemodus wird der Bildschirm schwarz. Bei Warnung, kritischem Stand oder Sensorfehler
  steht dort stattdessen dauerhaft in Rot der Restfüllstand, „Füllstand niedrig“ bzw. „Bitte
  nachfüllen!“ und wie viele Tage das Öl noch reicht. Solange weniger als 30 Tage Messdaten
  vorliegen, steht dabei, auf wie vielen Tagen die Schätzung beruht. Es blinkt nichts.
- Die Hintergrundbeleuchtung bleibt dabei immer an. Jedes Einschalten der Beleuchtung lässt die
  Versorgung auf dem Board kurz einbrechen; das brachte den ESP32 zum Absturz, trennte den
  USB-Wandler (COM-Port) und ließ den TOF10120 hängen.
- **Der erste Tipp weckt nur** das Display und löst keine Schaltfläche aus.
- *Vorschau (10 s)* zeigt die Anzeige des Ruhemodus zur Probe, *Ruhemodus jetzt* schaltet sofort um.
- Die Warnanzeige lässt sich in den Einstellungen abschalten (dann bleibt der Bildschirm schwarz).

### Einstellungen speichern
Sobald am Display etwas geändert wird, erscheint unten eine Leiste **„Ungespeicherte Änderungen“**
mit *Verwerfen* und *Speichern*. *Jetzt = VOLL/LEER* und WLAN-Änderungen gelten sofort.
Wird die Kalibrierung inzwischen über die Webseite geändert, übernimmt das Display die neuen
Werte für alle Karten, die gerade nicht bearbeitet werden.

### Prognose
Die Heizung braucht im Winter viel und im Sommer fast kein Öl. Eine lineare Hochrechnung
(„Verbrauch der letzten 7 Tage × Tage“) wäre deshalb im Herbst viel zu optimistisch und im Winter
zu pessimistisch. Das Gerät rechnet stattdessen mit **Gradtagen** (G20/15: an jedem Tag mit
einem Tagesmittel unter 15 °C zählt 20 °C minus Tagesmittel):

1. Aus dem eigenen Verlauf der letzten bis zu 60 Tage lernt es, wie viele **Liter je Gradtag**
   die Anlage verbraucht (mindestens 7 Tage Verlauf und 40 Gradtage nötig). Der Wert wird im
   internen Speicher gemerkt, damit er auch im Sommer zur Verfügung steht.
2. Für die nächsten Tage nimmt es die Gradtage aus
   - den **Wetterdaten** von [Open-Meteo](https://open-meteo.com) (kostenlos, ohne Anmeldung) für
     die **Postleitzahl** aus den Einstellungen (Standard 38364): gemessene Temperaturen der
     letzten 92 Tage und Vorhersage der nächsten 16 Tage, abgerufen stündlich. Kennt Open-Meteo
     die Postleitzahl nicht, wird der Ortsname beim Verzeichnis [OpenPLZ](https://www.openplzapi.org)
     nachgeschlagen und der Ort darüber gesucht;
   - danach und ohne Internet oder ohne PLZ aus einem **Monatsprofil** mit langjährigen
     Mittelwerten für Deutschland (Rückfallebene).
3. Daraus ergibt sich Tag für Tag der Füllstand und damit das Datum für Warnschwelle und leeren
   Tank (bis 2 Jahre voraus). Die Übersicht zeigt z. B. „Prognose: Warnung 14.01.27 · leer 03.03.27“.

Aus denselben Wetterdaten zeigt die Statusleiste die **aktuelle Außentemperatur**, die Karte
*Verlauf & Prognose* zusätzlich Tiefst- und Höchstwert von heute.

Mit jeder Heizperiode wird der gelernte Faktor genauer. Standort, letzter Abruf und Faktor
stehen unter *Einstellungen → Verlauf & Prognose*. Die Abfrage läuft im Hintergrund und bremst
die Oberfläche nicht. An Open-Meteo wird nur die Postleitzahl bzw. deren Koordinaten gesendet.

> Die Beleuchtung dieses Boards kann nur ein- und ausgeschaltet, aber nicht gedimmt werden
> (sie hängt am IO-Expander, nicht an einem PWM-Pin). Weil schon das Einschalten die
> Versorgung stört, bleibt sie an; „aus“ heißt schwarzer Bildschirm.

---

## 5. Weboberfläche und Schnittstelle

Erreichbar unter `http://oeltank.local` oder über die IP-Adresse (steht unter *Einstellungen → Info*).

| Pfad | Methode | Beschreibung |
|---|---|---|
| `/` | GET | Webseite (eine `index.html` auf der SD-Karte hat Vorrang) |
| `/api/status` | GET | aktueller Zustand als JSON (Felder wie V6, plus Ergänzungen) |
| `/api/config` | POST | Kalibrierung setzen: `full`, `empty`, `capacity` (Tankinhalt 1–100.000 l) |
| `/api/history?hours=168` | GET | Verlauf als JSON `[[Unix-Zeit, Prozent, Liter], …]` |
| `/measurements.csv` | GET | Messwerte herunterladen |
| `/update` | GET | Seite für das Firmware-Update über WLAN |
| `/api/update` | POST | Firmware hochladen (Formular-Upload, Passwort im Header `X-OTA-Password`) |

Beispiel `/api/status`:
```json
{"version":"T1.0","valid":true,"distance":812,"percent":48.5,"liters":2134,
 "capacity":4400,"distFull":400,"distEmpty":1200,"time":"27.11.2026 14:05:00",
 "rssi":-61,"sd":true,"uptime":3600,
 "state":"Füllstand OK","level":1,"warnPct":10,"critPct":5,"avgPerDay":12.40,
 "forecastWarn":"14.01.2027","forecastEmpty":"03.03.2027","forecastSource":"Wetterdaten Schöningen",
 "build":"T1.2 (6b2d2e7, 01.12.2026)","outdoorTemp":3.2,"tempMin":-1.0,"tempMax":5.4,
 "resetReason":"Einschalten/Reset-Taste","boots":3,"crashes":0,"ota":true}
```

Die Webseite wird nur an einer Stelle gepflegt: **`4SD/index.html`**. Beim Build erzeugt
`tools/embed_html.py` daraus automatisch `include/web_page.h` (wie in V6).

`level`: 0 = wartet auf Messung, 1 = OK, 2 = Warnung, 3 = kritisch, 4 = Sensorfehler.
`outdoorTemp`, `tempMin`, `tempMax` sind `null` ohne Wetterdaten. `boots` und `crashes` zählen die
Starts bzw. Abstürze (Absturz, Watchdog, Unterspannung) seit dem letzten Firmware-Update.
`forecastWarn`/`forecastEmpty` sind leer, solange es noch keine Prognose gibt oder die Schwelle
schon erreicht ist.

> **Schutz der Kalibrierung:** `/api/config` nimmt nur Anfragen an die eigene Adresse
> (`oeltank.local` oder die IP) an und lehnt Anfragen ab, die ein Browser von einer fremden
> Webseite aus schickt (HTTP 403). So kann keine Internetseite über deinen Browser die
> Kalibrierung verstellen. Ein Passwort gibt es nicht: das Gerät nicht ins Internet freigeben.

---

## 6. Dateien auf der SD-Karte

**config.csv** – eine Zeile. Die ersten drei Spalten sind wie bei V6, danach folgen die
Einstellungen der Touch-Variante:

| Spalte | Bedeutung | Standard |
|---|---|---|
| 1 | Abstand bei vollem Tank (mm) | 400 |
| 2 | Abstand bei leerem Tank (mm) | 1200 |
| 3 | Tankinhalt (l) | 4400 |
| 4 | Warnschwelle (%) | 10 |
| 5 | kritische Schwelle (%) | 5 |
| 6 | Ruhemodus nach … Sekunden (10–600) | 30 |
| 7 | Warnanzeige im Ruhemodus (1 = an, 0 = schwarz) | 1 |
| 8 | Diagramm in Litern (1) oder Prozent (0) | 0 |
| 9 | Schwellen im Diagramm zeigen (1/0) | 1 |
| 10 | Postleitzahl für die Wetterdaten (leer = nur Monatsprofil) | 38364 |
| 11 | Messwerte ab … mm gelten als „kein Echo“ (500–2000) | 1990 |

```
400.0,1200.0,4400.0,10,5,30,1,0,1,38364,1990
```
Fehlende Spalten (z. B. eine V6-Datei mit drei oder eine V5-Datei mit zwei Werten) behalten
ihren bisherigen Wert; beim nächsten Speichern wird die Datei vollständig geschrieben.
Zum Ändern die Datei am PC bearbeiten und das Gerät neu starten. Beim Start hat `config.csv` Vorrang. Zusätzlich liegt eine Kopie im internen Speicher, damit das
Gerät auch ohne SD-Karte richtig rechnet.

**measurements.csv** – eine Zeile pro Stunde, identisch zu V6:
```
Datum,Messwert,Prozentwert,Restmenge
2026-11-27 14:00,812,48.5,2134
```
Beim Start werden die letzten 90 Tage für das Diagramm eingelesen.

**wifi.txt** (optional) – WLAN-Zugangsdaten, eine Zeile pro Netz im Format `SSID;Passwort`
(bis zu 5 Netze, Zeilen mit `#` werden ignoriert):
```
# Heimnetz
FRITZ!Box 7590 XY;MeinGeheimesPasswort
Keller-Repeater;NochEinPasswort
# Passwort für Firmware-Updates über WLAN (kein WLAN-Netz)
OTA;EinAnderesPasswort
```
Die Datei wird bei jedem Start gelesen: Neue Netze kommen dazu, bei bekannten Netzen wird das
Passwort aktualisiert. Sie bleibt auf der Karte, damit du sie bei einem neuen Passwort einfach
ändern kannst. Achtung: Das Passwort steht dort im Klartext. Ein Netz, das am Display gelöscht
wurde, aber noch in `wifi.txt` steht, ist nach dem nächsten Start wieder da.

**index.html** (optional) – ersetzt die eingebaute Webseite.

---

## 7. Aufbau des Codes

```
platformio.ini              Board, Plattform, Bibliotheken
local_ota.ini.example       Vorlage für das Flashen über WLAN aus VS Code
include/
  lv_conf.h                 LVGL-Konfiguration (Farbtiefe, Schriften, Widgets)
  secrets.example.h         Vorlage für WLAN-Zugangsdaten
4SD/index.html              Webseite (wird in die Firmware eingebettet)
CHANGELOG.md                Änderungen je Firmware-Version
tools/
  embed_html.py             erzeugt include/web_page.h beim Build
  version.py                erzeugt include/version_info.h (Git-Stand, Build-Datum)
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
    ota.*                   Firmware-Update über WLAN (ArduinoOTA, Passwort aus wifi.txt)
    sysinfo.*               Neustart-Grund und Zähler (Abstürze erkennen)
    power.*                 Ruhemodus, Aufwecken per Touch, Warnanzeige
    forecast.*              Verbrauchsprognose (Gradtage, Wetterdaten, Monatsprofil)
  ui/
    ui.*                    komplette Touch-Oberfläche (LVGL)
    fonts/                  Schriften mit Umlauten (generiert)
```

**Ablauf:** `loop()` ruft nacheinander `level::loop()` (alle 5 s messen, eine Einzelmessung pro
Durchlauf, damit nichts blockiert), `storage::loop()` (stündlich speichern), `forecast::loop()`,
`net::loop()`, `web::loop()`, `power::loop()`, `ui::loop()` (Anzeige alle 0,5 s prüfen, gezeichnet
wird nur, was sich geändert hat) und `display::loop()` (LVGL zeichnet) auf. Alles läuft in einer
Schleife. Einzige Ausnahme ist der Abruf der Wetterdaten: Er läuft in einem eigenen kurzen Task
und übergibt sein Ergebnis über ein Flag an `forecast::loop()`.

Startet das Display nicht, laufen Messung, SD-Protokoll, Prognose und Webseite ohne Anzeige weiter.

**Regel für Änderungen:** Die Oberfläche (`ui/`) liest Werte nur über die Funktionen der
`app/`-Module. Die `app/`-Module wissen nichts über das Display. Wer z. B. die Berechnung ändert,
muss nur `level.cpp` anfassen.

---

## 8. Typische Änderungen

| Ich möchte … | Datei | Stelle |
|---|---|---|
| anderes Messintervall | `src/app/level.cpp` | `MEASURE_INTERVAL_MS` |
| Prognose: Heizgrenze, Monatsprofil | `src/app/forecast.cpp` | `kdFromTemp()`, `PROFILE_KD` |
| andere Postleitzahl | Display oder `config.csv` | Spalte 10 |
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
| „Sensor: kein Echo“ | Der Sensor antwortet, sieht aber kein Ziel (meldet ca. 2000 mm): Schutzfolie, schräge, dunkle oder glänzende Fläche, Abstand zu groß. Nach 30 s setzt die Firmware den I2C-Bus zurück. Hilft das nicht, hängt der Sensor selbst: Board ausschalten, Sensor ab- und wieder anstecken. Grenze unter *Tank & Kalibrierung* („Kein Echo ab“) |
| Statusleiste: Auge rot, „Sensorfehler“ | TOF10120 nicht angeschlossen, SDA/SCL vertauscht oder Abstand außerhalb 10–2000 mm |
| Statusleiste: SD-Symbol rot | keine Karte oder nicht FAT32 formatiert; Messwerte werden dann nicht gespeichert |
| „Uhrzeit wird gesucht…“ | kein WLAN oder kein Internet; ohne Uhrzeit wird nichts protokolliert |
| `[TOUCH] GT911 nicht gefunden` | Board kurz stromlos machen; meldet sich der Touch an 0x14 statt 0x5D, ist das ebenfalls in Ordnung |
| Touch reagiert an falscher Stelle | `TOUCH_MIRROR_X/Y` bzw. `TOUCH_SWAP_XY` in `board.h` |
| Bild wandert oder flackert bei WLAN-Verkehr | `LCD_PCLK_HZ` in `board.h` verringern |
| Prognose zeigt „Monatsprofil“ statt Wetterdaten | kein Internet, keine/falsche PLZ; Meldung steht unter *Einstellungen → Verlauf & Prognose* |
| „Prognose: noch zu wenig Verlaufsdaten“ | erst ab 7 Tagen Verlauf in der Heizperiode; danach bleibt der gelernte Wert erhalten |
| Display blendet auf, Statusleiste springt von „offline“ auf WLAN | Das Gerät ist neu gestartet. Grund und Zahl der Abstürze stehen unter *Einstellungen → Info* bzw. in `/api/status` |
| Build bricht ab mit „Veraltete sdkconfig“ | Nach einer Änderung an `custom_sdkconfig` in `platformio.ini` die Dateien `sdkconfig.waveshare_s3_lcd43` und `sdkconfig.defaults` im Projektordner löschen, dann neu bauen (dauert 10–20 Minuten) |
| Update über WLAN gesperrt | Zeile `OTA;Passwort` in `wifi.txt` fehlt; Karte einstecken und neu starten |
| Upload schlägt fehl | BOOT-Taste halten, RESET kurz drücken, BOOT loslassen, erneut hochladen |

---

## 10. Unterschiede zu V6

| | Mess-o V6 | Mess-o Touch 4.3 |
|---|---|---|
| Controller | ESP8266 (NodeMCU) | ESP32-S3 (Waveshare 4.3") |
| Anzeige | OLED 128×64 | Touch-LCD 800×480 |
| Bedienung | Taster | Touch |
| Warnung | LED | rote Warnanzeige im Ruhemodus |
| Kalibrierung | Webseite | Webseite **und** Touchscreen |
| WLAN-Daten | nur `secrets.h` | `secrets.h` und/oder Touchscreen |
| Warnschwellen | fest 10 % / 5 % | einstellbar, Standard 10 % / 5 % |
| Verlauf | nur CSV-Download | Diagramm am Display und auf der Webseite |
| Reichweite | – | Prognose nach Außentemperatur (Wetterdaten bzw. Monatsprofil) |
| Webserver | ESPAsyncWebServer | `WebServer` aus dem Arduino-Core (keine Zusatzbibliothek) |

Beide Projekte sind vollständig getrennt; dieses Repository enthält keinen Code-Verweis auf V6.
