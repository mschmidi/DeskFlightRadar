# DeskRadar mit kleinem Display (1,28 Zoll)

Alles in diesem Ordner gehört zum **1,28"-Display** (rund, 240×240, Controller **GC9A01**, 7 Anschlüsse). Steht hinten auf deinem Display etwas anderes, nimm den Ordner [`Display_2-1_Zoll`](../Display_2-1_Zoll/).

| Was | Wo |
|---|---|
| Bauanleitung für Kinder (ab 8 Jahren) | [`Bauanleitung_1-28_Zoll.pdf`](Bauanleitung_1-28_Zoll.pdf) zum Ausdrucken, [`Bauanleitung_1-28_Zoll.html`](Bauanleitung_1-28_Zoll.html) für den Browser |
| Programm | [`DeskRadar_1-28/`](DeskRadar_1-28/) |
| Druckdateien | [`3D/`](3D/), alte Fassungen in [`3D/Archiv/`](3D/Archiv/) |
| Einrichten, WLAN, OpenSky-Konto | [Haupt-README](../README.md#inbetriebnahme) |

## Verdrahtung

Die Kabel werden am ESP32 direkt angelötet, auf der Seite mit den Nummern. Am Display mit Stiftleiste genügen Steckkabel.

**ESP32-C3 Super Mini** (die Nummern stehen auf der Rückseite):

| Display | ESP32-C3 Super Mini |
|---|---|
| VCC | 3.3 |
| GND | G |
| SCL | 4 |
| SDA | 6 |
| CS | 7 |
| DC | 10 |
| RST | 3 |

Dieses Display hat kein `BL`, sein Licht ist immer an. VCC und GND liegen anders als beim 2,1"-Display, also immer nach dem Namen gehen. VCC gehört an **3.3**, nicht an 5V.

<details><summary>Verdrahtung für ein ESP32-WROOM DevKit</summary>

| Display | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO 18 |
| SDA | GPIO 23 |
| CS | GPIO 15 |
| DC | GPIO 2 |
| RST | GPIO 4 |

Das DevKit passt nicht in das Gehäuse in `3D/`.

</details>

Alle Pins stehen in [`display.h`](DeskRadar_1-28/display.h). Der **BOOT-Taster** dient als Einstellungstaste.

## Gehäuse drucken

Vier Teile, die ohne Schrauben und ohne Leim zusammenklicken. USB-C kommt hinten heraus. Außenmaße 58 × 70 × 107 mm.

> **Noch nicht probegedruckt.** Die Displaymaße (Platine 38 × 45,5 mm, Glas 35,6 mm) stammen aus Shopdaten. Zuerst Bildschirmplatte und Klemmrahmen drucken und prüfen, ob das Display einrastet.

| Datei | Inhalt | Lage auf dem Druckbett |
|---|---|---|
| [`1_Gehaeuse_1-28_V2.stl`](3D/1_Gehaeuse_1-28_V2.stl) | Gehäuse | geschlossene Seite unten |
| [`2_Seitendeckel_1-28_V2.stl`](3D/2_Seitendeckel_1-28_V2.stl) | Seitendeckel | Außenseite unten |
| [`3_Bildschirmplatte_1-28_V2.stl`](3D/3_Bildschirmplatte_1-28_V2.stl) | Platte mit rundem Ausschnitt | Vorderseite unten |
| [`4_Klemmrahmen_1-28_V2.stl`](3D/4_Klemmrahmen_1-28_V2.stl) | hält das Display von hinten | flach, Füße oben |

PLA, Schichthöhe 0,2 mm, ohne Stützen, zusammen etwa 95 g. Der Zusammenbau steht in der Bauanleitung, Station 5.

**Aktuell ist V2.** Größe und Version stehen im Dateinamen und vertieft auf jedem Teil (`1,28 V2`), an einer Stelle, die man nach dem Zusammenbau nicht mehr sieht. Teile ohne Aufdruck sind V1. V2 unterscheidet sich von der letzten V1 nur durch den Aufdruck, die Teile passen zusammen. Bei einer Änderung kommt das Teil mit neuer Nummer in `3D/` und sein Vorgänger ins Archiv.

In [`3D/Archiv/`](3D/Archiv/) liegen V1 als STL und die frühere Druckplatte (3MF).

## Programm aufspielen

1. Arduino IDE: im Boardverwalter **esp32 von Espressif** installieren (Version 2.0.17). Als Board **„ESP32C3 Dev Module“** wählen, dazu *Werkzeuge → USB CDC On Boot → Enabled*. Für das ESP32-WROOM: **„ESP32 Dev Module“**.
2. In der Bibliotheksverwaltung **ArduinoJson** (Version 7 oder neuer) und **LovyanGFX** (Version 1.2.28 oder neuer) installieren.
3. [`DeskRadar_1-28/DeskRadar_1-28.ino`](DeskRadar_1-28/DeskRadar_1-28.ino) öffnen und hochladen. Die drei `.h`-Dateien müssen im selben Ordner liegen. Das Display ist schon richtig eingestellt.
   - Wird das ESP32-C3 nicht erkannt: BOOT gedrückt halten, kurz RST drücken, BOOT loslassen, dann erneut hochladen.
   - Hängt der Upload beim ESP32-WROOM bei „Connecting…“, den BOOT-Taster gedrückt halten.
   - Mit Core 3.x ist das Programm für die Standard-Aufteilung zu groß; dann *Werkzeuge → Partition Scheme → Huge APP* wählen.

### Wenn das Bild nicht stimmt

Beim Start zeigt das Display kurz Rot, Grün und Blau. Die Einstellungen stehen in [`display.h`](DeskRadar_1-28/display.h):

| Problem | Einstellung |
|---|---|
| Bild bleibt schwarz, weiß oder ist verzerrt | Steht hinten auf dem Display wirklich GC9A01? Sonst den [anderen Ordner](../Display_2-1_Zoll/) nehmen |
| Bild steht auf dem Kopf | `DISPLAY_ROTATION` = 2 |
| Farben wie ein Foto-Negativ | `DISPLAY_INVERT` umschalten |
| Rot und Blau vertauscht | `DISPLAY_RGB` umschalten |
| Streifen oder Pixelfehler | `TFT_SPI_HZ` = `20000000` |
