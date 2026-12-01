# Änderungen

Die Firmware-Version (`FW_VERSION` in `src/app/settings.h`) wird bei jeder Auslieferung erhöht.
Jede Version bekommt in Git ein Tag mit demselben Namen (z. B. `T1.2`). Das Display zeigt unter
*Einstellungen → Info & Version* zusätzlich den Git-Stand und das Build-Datum, z. B.
`T1.2 (6b2d2e7, 01.12.2026)`. Ein `+` hinter dem Git-Stand bedeutet, dass mit nicht
eingecheckten Änderungen gebaut wurde.

## T1.4 (01.12.2026)
- Hintergrundbeleuchtung bleibt nach dem Start immer an. Ruhemodus = schwarzer Bildschirm;
  bei Warnung, kritischem Stand oder Sensorfehler steht dort dauerhaft eine rote Meldung mit
  Restprozent und geschätzten Tagen (mit Hinweis, auf wie vielen Tagen Messdaten sie beruht).
  Kein Blinken mehr. Das Einschalten der Beleuchtung ließ die Versorgung auf dem Board
  einbrechen (Abstürze beim Wecken, COM-Port-Abbrüche alle 2 s beim Blinken, hängender Sensor)
- Fehlerbehandlung aus dem internen RAM, damit Abstürze eine Meldung ausgeben

## T1.3 (01.12.2026)
- Sensor: Messwerte ab einer einstellbaren Grenze (Standard 1990 mm) gelten als „kein Echo“.
  Das Display zeigt dann „Sensor: kein Echo“ statt 0 % und Nachfüll-Alarm. Einstellbar unter
  *Einstellungen → Tank & Kalibrierung* und in `config.csv` (Spalte 11)
- Liefert der Sensor 30 s lang nur „kein Echo“, wird der I2C-Bus zurückgesetzt und der Sensor neu angemeldet
- Gemessene Abstände stehen im seriellen Log (bei Änderung um mehr als 5 mm)

## T1.2 (01.12.2026)
- Update über WLAN: Webseite `/update` und Upload aus VS Code (Passwort in `wifi.txt`, Zeile `OTA;…`)
- Außentemperatur in der Statusleiste, Tiefst-/Höchstwert in der Prognose-Karte, Wetter stündlich
- Postleitzahl, die Open-Meteo nicht kennt, wird über OpenPLZ gesucht (z. B. 38364 Schöningen)
- Neustart-Diagnose: Grund des letzten Neustarts, Starts und Abstürze seit dem Update
- Versionsanzeige mit Git-Stand und Build-Datum
- Absturz beim Wetterabruf direkt nach dem WLAN-Verbinden behoben (LWIP-Thread-Prüfung aus,
  Build bricht ab, falls eine veraltete sdkconfig sie wieder einschaltet)

## T1.1 (01.12.2026)
- Bild stabil: Bounce-Buffer mit Programmcode im PSRAM (Hybrid Compile), kein Zucken mehr
- WLAN-Zugangsdaten aus `wifi.txt` auf der SD-Karte
- Prognose nach Gradtagen mit Wetterdaten (Open-Meteo) und Monatsprofil als Rückfallebene
- Diagramm-Einstellungen am Display, PLZ in `config.csv`
- Fehlerbehebungen: Zeitzone vor dem Verlauf, nicht blockierende Messung, WLAN-Scan,
  Schutz der Kalibrierung gegen fremde Webseiten, GitHub-Build mit Komplettabbild

## T1.0 (27.11.2026)
- Erste Touch-Variante auf Basis von Mess-o V6
