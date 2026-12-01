# Projektverlauf Mess-o Touch 4.3 (27.11. bis 01.12.2026)

Zusammenfassung der Entwicklung bis zur Firmware **T1.4**, damit spätere Änderungen nachvollziehbar
bleiben. Die Änderungen je Version stehen in `CHANGELOG.md`.

## Ausgangslage und Auftrag
- Heizöl-Füllstandsanzeige auf dem Waveshare ESP32-S3-Touch-LCD-4.3 mit TOF10120-Sensor,
  eigenständig neben Mess-o V5/V6 (V5 wird nicht angefasst).
- Auftrag: Anwendung erheblich verbessern, jede Änderung vorab in einem Satz bestätigen lassen.
- Freigegeben: Fehlerbehebungen A1 bis A6, B1 bis B5, C1, D1, Verbrauchsprognose mit Wetterdaten
  (Open-Meteo, Postleitzahl 38364) und Monatsprofil als Rückfallebene.

## Was gebaut wurde
- **Prognose** nach Gradtagen (G20/15): gelernter Verbrauch je Gradtag, Wetterdaten stündlich,
  Monatsprofil ohne Internet. Findet Open-Meteo die PLZ nicht, wird der Ort über OpenPLZ gesucht.
- **Oberfläche:** Speichern-Leiste, Diagramm-Einstellungen am Display und in `config.csv`,
  Außentemperatur in der Statusleiste, Versionsanzeige mit Git-Stand und Build-Datum.
- **WLAN:** Zugangsdaten aus `wifi.txt` auf der SD-Karte (Passwortwechsel ohne Flashen).
- **Updates über WLAN:** Webseite `/update` mit Passwort aus `wifi.txt` (Zeile `OTA;…`).
- **Sensor:** einstellbare Grenze „kein Echo“ (Standard 1990 mm), I2C-Bus-Reset bei hängendem
  Sensor, Messwerte im seriellen Log.
- **Diagnose:** Grund des letzten Neustarts sowie Starts und Abstürze seit dem Update
  (Info-Karte, `/api/status`, Webseite), Absturzbericht aus dem internen RAM.
- **Ruhemodus:** schwarzer Bildschirm, bei Warnung dauerhaft rote Meldung mit Restprozent,
  Restlaufzeit und Datenbasis. Kein Blinken mehr.
- **CI:** GitHub Actions baut Firmware und Komplettabbild bei jedem Push.

## Fehlersuche an der Hardware (was die Ursachen waren)
| Beobachtung | Ursache | Lösung |
|---|---|---|
| Schwarzes Bild, Boot-Schleife nach dem Flashen | Absturz beim Schreiben in den Flash, solange der RGB-Bounce-Buffer aktiv war | Hybrid-Compile mit Programmcode im PSRAM (XIP), Waveshare-Einstellungen |
| Bild wandert um einige Pixel | Bounce-Buffer fehlte | Bounce-Buffer wieder an (mit XIP) |
| Absturz kurz nach dem WLAN-Verbinden | LWIP-Thread-Prüfung beim ersten HTTPS-Abruf | `CONFIG_LWIP_CHECK_THREAD_SAFETY=n` |
| Korrektur wirkte lokal nicht | alte, automatisch erzeugte `sdkconfig` überstimmte `platformio.ini` | Build bricht jetzt per `#error` ab, wenn die Konfiguration veraltet ist |
| Abstürze beim Wecken, COM-Port bricht im Blinktakt ab, Sensor hängt | Einschalten der Hintergrundbeleuchtung lässt die Versorgung auf dem Board einbrechen (auch mit anderem Netzteil und Akku) | Beleuchtung bleibt nach dem Start immer an |
| Sensor zeigt stur 2 m | TOF10120 meldet „kein Echo“ bzw. hing nach Abstürzen | Grenze „kein Echo“, Bus-Reset, Sensor stromlos neu stecken |
| Board startet mit Sensor im Download-Modus | GPIO0 liegt beim Start auf LOW (Adapter bzw. USB-Wandler am PC) | Sensor erst nach dem Start anstecken |

## Offene Punkte
- Verdrahtung des TOF-Adapters klären: Boot im Download-Modus mit gestecktem Sensor. Am Tank
  ohne PC prüfen, ob das Board nach Stromausfall von selbst startet.
- Nach einem OTA-Update zählt die Diagnose den gewollten Neustart als „Watchdog“.
- Hochladen über die Update-Webseite brach beim ersten Versuch oft ab; Wiederholen hilft.
- Upload direkt aus VS Code (espota) scheitert, vermutlich an der Windows-Firewall.
- Pull Request #1 ist noch nicht zusammengeführt.

## Arbeitsweise
- Änderungen wurden vorab in einem Satz bestätigt. Rückmeldungen auf Deutsch.
- Zugangsdaten (`secrets.h`, `wifi.txt`, OTA-Passwort) gehören nie ins Git und nicht in den Chat.
- Git-Tags (z. B. `T1.4`) gehören zu jeder ausgelieferten Firmware-Version.
