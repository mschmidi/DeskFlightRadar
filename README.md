# DeskRadar – Tisch-Flugradar

Rundes Display an einem ESP32, das die Flugzeuge in der Umgebung als Radarbild zeigt: Dreiecke in Flugrichtung, Rufzeichen, Route (z. B. ZRH → LHR), Höhe, Geschwindigkeit und einen umlaufenden Radarstrahl.

## Welches Display hast du?

Es gibt zwei Größen. **Nimm nur den Ordner, der zu deinem Display passt.** Darin liegt alles: Programm, Bauanleitung und Druckdateien. Teile aus dem anderen Ordner passen nicht.

| | Großes Display | Kleines Display |
|---|---|---|
| **Ordner** | **[`Display_2-1_Zoll/`](Display_2-1_Zoll/)** | **[`Display_1-28_Zoll/`](Display_1-28_Zoll/)** |
| Größe | 2,1 Zoll, 360 × 360 | 1,28 Zoll, 240 × 240 |
| Steht hinten drauf | GC9B72 | GC9A01 |
| Anschlüsse | 10 | 7 |
| Bauanleitung (ab 8 Jahren) | [PDF](Display_2-1_Zoll/Bauanleitung_2-1_Zoll.pdf) | [PDF](Display_1-28_Zoll/Bauanleitung_1-28_Zoll.pdf) |
| Programm | [`DeskRadar_2-1/`](Display_2-1_Zoll/DeskRadar_2-1/) | [`DeskRadar_1-28/`](Display_1-28_Zoll/DeskRadar_1-28/) |
| Druckdateien | [`3D/`](Display_2-1_Zoll/3D/) | [`3D/`](Display_1-28_Zoll/3D/) |

Die Größe steht in jedem Dateinamen: `2-1` oder `1-28`. Alte Dateien liegen in `3D/Archiv/`, zum Bauen braucht man sie nicht.

## Inbetriebnahme

1. Beim ersten Start öffnet das Gerät das WLAN **DeskRadar-Setup** und zeigt dafür einen **WLAN-QR-Code** auf dem Display. Mit der Handy-Kamera scannen und „Verbinden“ antippen. Das Passwort wird zufällig erzeugt und bleibt danach gleich; es steht auch im seriellen Monitor.
2. Die Einstellungsseite öffnet sich automatisch, sonst `http://192.168.4.1` aufrufen.
3. Eintragen:
   - Heim-WLAN (aus der Liste wählen oder „Anderes Netzwerk …“)
   - Standort: Koordinaten in ein Feld, z. B. aus Google Maps kopiert (`47.37690, 8.54170`)
   - Reichweite (5–250 km); die Seite zeigt, wie oft dann neue Daten kommen
   - Anzeige: Radarstrahl, gelandete Flugzeuge ausblenden, Einheiten
   - Optional das OpenSky-Konto: `credentials.json` auswählen
4. „Speichern & starten“ drücken.

**Später etwas ändern:** Im Heim-WLAN `http://deskradar.local` öffnen (oder die IP-Adresse; beides steht nach dem Start einige Sekunden auf dem Display). Ohne Heim-WLAN: den **BOOT-Taster 3 Sekunden halten**, dann startet das Gerät wieder mit dem Setup-WLAN. Leer gelassene Passwortfelder und ein bereits verbundenes OpenSky-Konto behalten den gespeicherten Wert; das Secret wird nie an die Seite geschickt.

### OpenSky-Konto (empfohlen)

Auf opensky-network.org ein Konto anlegen, dann unter **Account → API Client → Create Credential** die Zugangsdaten erzeugen und `credentials.json` herunterladen. Auf der Einstellungsseite diese Datei auswählen (am Computer auch hineinziehen); die Seite liest `clientId` und `clientSecret` direkt im Browser aus. Die Client-ID heißt `<Login>-api-client`, der Login kann auch die E-Mail-Adresse sein. Fehlt die Endung `-api-client`, wird sie ergänzt. Von Hand eintragen geht weiterhin.

Öffnet sich die Dateiauswahl im Anmeldefenster des iPhones nicht, die Seite in Safari unter `http://192.168.4.1` bzw. `http://deskradar.local` öffnen.

| Zugang | Tageskontingent | Aktualisierung bei Reichweite bis ca. 200 km |
|---|---|---|
| ohne Konto | 400 Credits | ca. alle 4 min |
| mit Konto | 4 000 Credits | ca. alle 25 s |

Das Intervall wird aus der Größe des abgefragten Gebiets berechnet, mit 10 % Reserve, damit das Kontingent für 24 Stunden reicht. Ab etwa 200 km kostet jede Abfrage 2 Credits, dann halbiert sich die Aktualisierungsrate. Ist das Limit trotzdem erreicht (HTTP 429), wartet das Gerät die von OpenSky genannte Zeit ab und zeigt das auf dem Display an.

## ESP32-C3 Super Mini: WLAN verbindet nicht

Die Antenne des Super Mini ist schlecht abgestimmt; mit voller Sendeleistung brechen Verbindungen oft ab. Der Sketch setzt die Sendeleistung deshalb auf 8,5 dBm (`applyTxPower()`), das reicht auf dem Schreibtisch.

## Für Entwickler

Das Programm ist in beiden Ordnern gleich. Nur `display_groesse.h` unterscheidet sich, dort steht das Display. Geändert wird im Ordner für 2,1", danach kopiert `python Werkzeug/code_abgleichen.py` die Änderung in den Ordner für 1,28". Mit `--pruefen` meldet das Skript nur, ob beide gleich sind.

`node Werkzeug/bauanleitung_pdf.js <Bauanleitung.html>` erzeugt das PDF neu.

Kompiliert mit ESP32-Core **2.0.17**. Das Radarbild wird mit 16 festen Farben (4 Bit pro Pixel) aufgebaut und braucht so beim 2,1"-Display 65 KB RAM statt 130 KB (beim 1,28" 29 KB). Mit 8 Bit bliebe auf dem ESP32-C3 zu wenig Speicher für WLAN und TLS. Die Bildrate liegt beim 2,1"-Display bei höchstens 15 Bildern pro Sekunde, weil ein Vollbild über SPI rund 40 ms dauert, beim 1,28" bei höchstens 25.

## Herkunft

Die Flugdaten kommen von der [OpenSky Network API](https://opensky-network.org/), die Routen von [adsbdb.com](https://www.adsbdb.com/). Die Firmware basiert auf `code V8` aus [arvis91/deskradar](https://github.com/arvis91/deskradar) von GeGeLv. Die Gehäuseform folgt dem Modell „Desk radar (flightradar) V9 Final“ von GeGe auf [Printables](https://www.printables.com/model/1734549-desk-radar-flightradar-v9-final).

## Lizenz

- **Gehäuse und Bauanleitungen** (`3D/`, `Bauanleitung_*`): [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/deed.de), © 2026 mschmidi.
- **Programm**: Die eigenen Änderungen und die Skripte in `Werkzeug/` stehen unter der [MIT-Lizenz](LICENSE). Für die übernommenen Teile aus [arvis91/deskradar](https://github.com/arvis91/deskradar) liegen die Rechte beim ursprünglichen Autor. Das Original nennt keine Lizenz; wer das Programm weiterverwenden will, fragt am besten dort nach.

## Änderungen gegenüber dem Original (`code V8`)

**Sicherheit**
- Das Setup-WLAN hat ein Zufallspasswort statt offen zu sein.
- Gespeicherte Passwörter und das Client-Secret werden nie mehr in die Einstellungsseite geschrieben. Im Original konnte jeder im Setup-WLAN das Secret ohne PIN im Seitenquelltext lesen.
- WLAN-Namen werden für die Anzeige im HTML maskiert, Zugangsdaten beim Login URL-kodiert.
- Captive Portal: Die Einstellungsseite öffnet sich auf dem Handy von selbst.
- Die bisherige feste Geräte-PIN ist optional (`DEVICE_PIN`).
- Optional lässt sich eine Root-CA eintragen (`OPENSKY_ROOT_CA`). Ohne sie wird das TLS-Zertifikat, wie im Original, nicht geprüft.

**Stabilität**
- Das Abrufintervall richtet sich nach dem Tageskontingent. Das Original verbrauchte es nach etwa 12 Stunden.
- HTTP 429 wertet `X-Rate-Limit-Retry-After-Seconds` aus; andere Fehler führen zu einer wachsenden Wartezeit (bis 5 min).
- Die API-Antwort wird als Datenstrom gelesen und gefiltert, statt sie als `String` in den RAM zu laden. Fehler beim Einlesen werden erkannt.
- Netzwerk und Abruf laufen in einem eigenen FreeRTOS-Task (beim zweikernigen ESP32 auf Core 0). Die Animation ruckelt beim Abruf nicht mehr. Auf dem einkernigen ESP32-C3 kann sie beim Verbindungsaufbau kurz stocken.
- Das Token wird ohne `millis()`-Überlauf geprüft; vorher gab es nach 49 Tagen Probleme.
- Weiterleitungen (HTTP 308) werden korrekt verfolgt.

**Darstellung**
- Es werden die **30 nächsten** Flugzeuge gezeigt statt die ersten 30 der API-Liste.
- Flugzeuge am Boden lassen sich ausblenden.
- `geo_altitude` dient als Ersatz für eine fehlende Höhe; ohne Rufzeichen wird die ICAO-Adresse angezeigt.
- Die Entfernungsringe entsprechen der Reichweite und sind beschriftet (km bzw. nm).
- Beschriftungen überlappen nicht mehr; nahe Flugzeuge haben Vorrang. Am rechten Rand wird links beschriftet.
- Bei aktivem Radarstrahl verblassen Ziele nur noch und verschwinden nicht mehr eine halbe Umdrehung lang.
- Fehler und Limits erscheinen als Statuszeile auf dem Display.

**Einrichtung (neu)**
- WLAN-QR-Code statt Passwort auf dem Display.
- Neu gestaltete Einstellungsseite (`setup_page.h`): hell/dunkel, WLAN-Liste mit Signalstärke, Koordinaten in einem Feld, Schieberegler für die Reichweite mit Anzeige des Abrufintervalls, Upload der `credentials.json`.
- Einstellungen im Heim-WLAN jederzeit unter `http://deskradar.local` (mDNS). Gespeichert wird nur mit eigenem Request-Header, damit fremde Webseiten nichts ändern können.

**Flugrouten (neu)**
- Unter dem Rufzeichen steht die geplante Route, z. B. `ZRH → LHR`, von [adsbdb.com](https://www.adsbdb.com/). Abgefragt wird nur für Rufzeichen von Fluggesellschaften (3 Buchstaben + Nummer), höchstens alle 1,5 s in den Pausen zwischen den OpenSky-Abrufen. Bis zu 64 Routen werden 6 Stunden zwischengespeichert.
- Es ist die geplante Strecke zum Rufzeichen; bei Umleitungen kann sie abweichen. Privat-, Rettungs- und Militärflüge haben meist keine Route.

Die gespeicherten Einstellungen sind zur Original-V8 kompatibel. Ein schon eingerichtetes Gerät behält WLAN, Standort und Zugangsdaten.
