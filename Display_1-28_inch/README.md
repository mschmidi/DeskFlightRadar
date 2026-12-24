# DeskRadar with the small display (1.28 inch)

Everything in this folder is for the **1.28" display** (round, 240×240, controller **GC9A01**, 7 connections). If the back of your display says something else, use the folder [`Display_2-1_inch`](../Display_2-1_inch/).

| What | Where |
|---|---|
| Build guide for children (ages 8 and up), English | [PDF](Build_Guide_1-28_inch_EN.pdf) for printing, [HTML](Build_Guide_1-28_inch_EN.html) for the browser |
| Build guide for children (ages 8 and up), German | [PDF](Build_Guide_1-28_inch_DE.pdf) for printing, [HTML](Build_Guide_1-28_inch_DE.html) for the browser |
| Program | [`DeskRadar_1-28/`](DeskRadar_1-28/) |
| Print files | [`3D/`](3D/), old versions in [`3D/Archive/`](3D/Archive/) |
| Setup, Wi-Fi, OpenSky account | [main README](../README.md#getting-started) |

## Wiring

The wires are soldered directly to the ESP32, on the side with the numbers. On a display with a pin header, jumper wires are enough.

**ESP32-C3 Super Mini** (the numbers are on the back):

| Display | ESP32-C3 Super Mini |
|---|---|
| VCC | 3.3 |
| GND | G |
| SCL | 4 |
| SDA | 6 |
| CS | 7 |
| DC | 10 |
| RST | 3 |

This display has no `BL`, its light is always on. VCC and GND are in a different order than on the 2.1" display, so always go by the name. VCC goes to **3.3**, not to 5V.

<details><summary>Wiring for an ESP32-WROOM DevKit</summary>

| Display | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO 18 |
| SDA | GPIO 23 |
| CS | GPIO 15 |
| DC | GPIO 2 |
| RST | GPIO 4 |

The DevKit does not fit into the case in `3D/`.

</details>

All pins are defined in [`display.h`](DeskRadar_1-28/display.h). The **BOOT button** is the settings button.

## Printing the case

Four parts that click together without screws and without glue. USB-C comes out at the back. Outer dimensions 58 × 70 × 107 mm.

> **Not test-printed yet.** The display dimensions (board 38 × 45.5 mm, glass 35.6 mm) come from shop data. Print the screen plate and the clamp frame first and check that the display clicks in.

| File | Content | Position on the print bed |
|---|---|---|
| [`1_Case_1-28_V3.stl`](3D/1_Case_1-28_V3.stl) | case | closed side down |
| [`2_Side_Cover_1-28_V3.stl`](3D/2_Side_Cover_1-28_V3.stl) | side cover | outside down |
| [`3_Screen_Plate_1-28_V3.stl`](3D/3_Screen_Plate_1-28_V3.stl) | plate with the round opening | front down |
| [`4_Clamp_Frame_1-28_V3.stl`](3D/4_Clamp_Frame_1-28_V3.stl) | holds the display from behind | flat, feet up |

PLA, 0.2 mm layer height, no supports, about 95 g in total. Assembly is described in the build guide, station 5.

**Current versions: all four case parts V3.** Size and version are part of the file name and engraved on every part (`1,28 V3`), in a place you no longer see after assembly. Parts without this mark are V1. V2 differs from the last V1 only by the mark, so the parts fit together. Two pairs belong together: print the V3 screen plate with the V3 clamp frame, and the V3 case with the V3 side cover. A V3 side cover does not fit a V2 case, or the other way round. The V3 screen plate fits both cases. What V3 changes, based on a test print of the 2.1" version: the clamp frame is 0.5 mm wider, the hooks reach further over it, and the opening is 0.3 mm larger. The 1.28" version itself has not been test-printed yet. The side cover now has six clips instead of four (new: in the visor and low on the back), and the clips grip 1.8 mm instead of 0.7 mm. The new case and side cover have not been test-printed yet. When a part changes, it goes into `3D/` with a new number and its predecessor into the archive.

[`3D/Archive/`](3D/Archive/) contains V1 and replaced V2 parts as STL and the earlier print plate (3MF).

## Uploading the program

1. Arduino IDE: install **esp32 by Espressif** in the Boards Manager (version 2.0.17). Choose **"ESP32C3 Dev Module"** as the board and set *Tools → USB CDC On Boot → Enabled* and *Tools → Partition Scheme → **Huge APP (3MB No OTA/1MB SPIFFS)***. For the ESP32-WROOM: **"ESP32 Dev Module"**.
2. In the Library Manager, install **ArduinoJson** (version 7 or newer) and **LovyanGFX** (version 1.2.28 or newer).
3. Open [`DeskRadar_1-28/DeskRadar_1-28.ino`](DeskRadar_1-28/DeskRadar_1-28.ino) and upload it. The three `.h` files must be in the same folder. The display is already set correctly.
   - If the ESP32-C3 is not detected: hold BOOT, briefly press RST, release BOOT, then upload again.
   - If the upload to the ESP32-WROOM hangs at "Connecting…", hold the BOOT button.
   - If the Arduino IDE says "Sketch too big", the partition scheme from step 1 is not set.

### If the image is not right

At startup the display briefly shows red, green and blue. The settings are in [`display.h`](DeskRadar_1-28/display.h):

| Problem | Setting |
|---|---|
| Image stays black, white or is distorted | Does the back of the display really say GC9A01? If not, use the [other folder](../Display_2-1_inch/) |
| Image is upside down | `DISPLAY_ROTATION` = 2 |
| Colors like a photo negative | toggle `DISPLAY_INVERT` |
| Red and blue swapped | toggle `DISPLAY_RGB` |
| Stripes or pixel errors | `TFT_SPI_HZ` = `20000000` |
