# Inbetriebnahme und Fehlersuche am 01.12.2026

Board: Waveshare ESP32-S3-Touch-LCD-4.3 (800×480, GT911, 8 MB Flash, 8 MB OPI-PSRAM),
Sensor TOF10120 an I2C (SDA = GPIO8, SCL = GPIO9). Geflasht über die UART-Buchse (CH343, COM5)
und über die Update-Webseite des Geräts.

Ergebnis: **Firmware T1.4 (Tag `T1.4`, Commit 3a985cd) läuft stabil**, inkl. WLAN aus `wifi.txt`,
Wetter/Prognose, Update über WLAN, Versionsanzeige und Ruhemodus ohne Blinken.

## Verlauf

| Schritt | Symptom | Ursache | Lösung |
|---|---|---|---|
| 1 | Schwarzer Bildschirm mit flackernder Linie | Boot-Schleife: „Cache disabled but cached memory region accessed“ im Bounce-Buffer-Interrupt des RGB-Panels, während NVS in den Flash schreibt (PSRAM dabei nicht erreichbar) | Displaytest bestätigte intakte Hardware. Erst Bounce-Buffer aus (8f44fee) |
| 2 | Bild wandert gelegentlich einige Pixel nach rechts | Ohne Bounce-Buffer kommt der DMA bei PSRAM-Last zu spät | Periodischer `esp_lcd_rgb_panel_restart` (3fa5a78) half nicht und verursachte Abstürze (ISR-Code im Flash) → verworfen |
| 3 | – | – | Bounce-Buffer wieder an, mit Hybrid-Build und `SPIRAM_XIP_FROM_PSRAM` / `FETCH_INSTRUCTIONS` / `RODATA` (63bc31d). **Bild steht ruhig** |
| 4 | Neustarts kurz nach WLAN-Verbindung („Offline → WLAN“, Display blendet auf) | `assert failed: udp_new_ip_type … Required to lock TCPIP core` beim Wetterabruf (HTTPClient → DNS ↔ SNTP) | `CONFIG_LWIP_CHECK_THREAD_SAFETY=n` (d9a6444) |
| 5 | Fix aus 4 wirkte nicht | Lokale, automatisch erzeugte `sdkconfig.waveshare_s3_lcd43` überstimmte `custom_sdkconfig`; pioarduino baute den Kern danach nicht neu, weil `sdkconfig.defaults` „passte“ | Beide Dateien löschen und neu bauen. Build-Schutz per `#error` (d0e6f8f) |
| 6 | Sensor zeigt dauerhaft 2 m | TOF10120 hing sich auf (nach Abstürzen/Umstecken) | T1.3: einstellbare Grenze „kein Echo“ (Standard 1990 mm), I2C-Neustart, Abstände im Log (0a48bf6) |
| 7 | Absturz beim Wecken per Touch, ohne Absturzbericht | Interrupt-Watchdog, Panic-Handler hing selbst (Saved PC in panicHandler / _xt_context_save) | T1.4: Hintergrundbeleuchtung bleibt an, Ruhemodus über Bildinhalt; Panic-Handler im IRAM (12ffe60, 3a985cd). **Weck-Test bestanden** |

## Neue Funktionen in dieser Sitzung

- WLAN-Zugangsdaten aus `wifi.txt` auf der SD-Karte (`SSID;Passwort`, eine Zeile pro Netz; Datei bleibt liegen,
  Änderungen wirken nach Neustart, kein Flashen nötig). Zeile `OTA;Passwort` aktiviert Updates über WLAN.
- Update über WLAN: Webseite `http://oeltank/update` (bzw. IP-Adresse) und ArduinoOTA (Port 3232).
- Postleitzahl-Suche über OpenPLZ, Außentemperatur in der Übersicht.
- Neustart-Diagnose (Grund, Starts/Abstürze seit Update) im Log und in `/api/status`.
- Versionsanzeige auf der Info-Karte: `T1.x (Commit, Build-Datum)`; Versionen als Git-Tags `T1.2`, `T1.3`, `T1.4`.
- Ruhemodus: schwarz, bei Warnung/kritisch/Sensorfehler dauerhaft rote Meldung mit Restprozent,
  geschätzten Tagen und Datenbasis (Schätzung erst ab 5 aufgezeichneten Tagen belastbar). Kein Blinken mehr.

## Bekannte offene Punkte

- **Start mit gestecktem TOF10120:** Das Board startet nach Reset/Einschalten in den Download-Modus
  (`boot:0x0`, GPIO0 beim Start LOW). Abhilfe vorerst: Sensor erst nach dem Start anstecken bzw.
  Strom kurz trennen. Adapter/Verdrahtung prüfen, sonst startet das Gerät nach Stromausfall nicht selbst.
- **COM5 fällt periodisch kurz weg**, nur mit der Mess-o-Firmware (nicht im Displaytest/Download-Modus).
  Verdacht: IO-Expander CH422G (EXIO5 = USB_SEL) bzw. Ausgangsbyte. Für Updates WLAN nutzen.
- **Neustart nach Update** wird als „Watchdog (Programm hing)“ gezählt.
- **Update-Webseite:** Der erste Upload-Versuch bricht oft ab, der zweite klappt. Bei einem ständig
  abstürzenden Stand kommt kein Upload durch → Kabel: BOOT halten, RESET, BOOT los, flashen, dann RESET.
- Updates per espota aus PlatformIO scheitern („No response from device“, vermutlich Windows-Firewall).
- Hintergrundbeleuchtung ist jetzt dauerhaft an; geschätzte Lebensdauer bis ca. 50 % Helligkeit
  rund 2½–6 Jahre Dauerbetrieb. Abschalten (z. B. nachts) erst wieder, wenn das Wecken stabil gelöst ist.

## Hinweise zum Bauen

- Hybrid-Build (pioarduino `custom_sdkconfig`): erster Build bzw. jede sdkconfig-Änderung dauert 10–20 min.
- Nach Änderungen an `custom_sdkconfig` die erzeugten Dateien `sdkconfig.waveshare_s3_lcd43` und
  `sdkconfig.defaults` im Projektordner löschen, sonst wird die Änderung nicht übernommen.
- Flashen per Kabel klappt nur zuverlässig im Download-Modus; der automatische Reset über RTS greift nicht.
