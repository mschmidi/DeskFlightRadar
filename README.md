# DeskRadar – desktop flight radar

A round display on an ESP32 that shows the aircraft around you as a radar image: triangles pointing in the direction of flight, callsign, route (e.g. ZRH → LHR), altitude, speed and a rotating radar sweep.

## Which display do you have?

There are two sizes. **Only use the folder that matches your display.** It contains everything: program, build guide and print files. Parts from the other folder do not fit.

| | Large display | Small display |
|---|---|---|
| **Folder** | **[`Display_2-1_inch/`](Display_2-1_inch/)** | **[`Display_1-28_inch/`](Display_1-28_inch/)** |
| Size | 2.1 inch, 360 × 360 | 1.28 inch, 240 × 240 |
| Printed on the back | GC9B72 | GC9A01 |
| Connections | 10 | 7 |
| Build guide (ages 8 and up) | [English](Display_2-1_inch/Build_Guide_2-1_inch_EN.pdf) · [Deutsch](Display_2-1_inch/Build_Guide_2-1_inch_DE.pdf) | [English](Display_1-28_inch/Build_Guide_1-28_inch_EN.pdf) · [Deutsch](Display_1-28_inch/Build_Guide_1-28_inch_DE.pdf) |
| Program | [`DeskRadar_2-1/`](Display_2-1_inch/DeskRadar_2-1/) | [`DeskRadar_1-28/`](Display_1-28_inch/DeskRadar_1-28/) |
| Print files | [`3D/`](Display_2-1_inch/3D/) | [`3D/`](Display_1-28_inch/3D/) |

The size is part of every file name: `2-1` or `1-28`. Old files are in `3D/Archive/`; you do not need them to build the radar.

**Airport codes to print:** [`Airport_Codes_A4_DE.pdf`](Airport_Codes_A4_DE.pdf) lists 220 airports with the three-letter codes shown on the radar, on one A4 page in large print (names in German). The selection focuses on flights that cross Switzerland. It fits both display sizes.

## Getting started

1. On first start, the device opens the Wi-Fi network **DeskRadar-Setup** and shows a **Wi-Fi QR code** on the display. Scan it with your phone camera and tap "Join network". The password is generated randomly and then stays the same; it is also shown in the serial monitor.
2. The settings page opens by itself. If not, open `http://192.168.4.1`. It is available in German and English (**DE / EN** at the top right). It starts in the language of your browser; once you choose one, the device remembers it.
3. Enter:
   - your home Wi-Fi (choose it from the list or "Other network …")
   - location: coordinates in one field, e.g. copied from Google Maps (`47.37690, 8.54170`); decimal commas work too. A new device starts with Zurich Airport
   - range (5–250 km); the page shows how often new data arrives
   - display: radar sweep, hide aircraft on the ground, units
   - optionally your OpenSky account: choose `credentials.json`
4. Press "Save & start".

**Changing something later:** open `http://deskradar.local` on your home Wi-Fi (or the IP address; both are shown on the display for a few seconds after startup). Without home Wi-Fi: **hold the BOOT button for 3 seconds** and the device restarts with the setup Wi-Fi. Password fields left empty and an OpenSky account that is already connected keep their stored value; the secret is never sent to the page.

**Location of the phone:** on the home Wi-Fi, the button "Use my current location" fills in the coordinates. Browsers only give the location to HTTPS pages, so the button briefly opens a small helper page ([`docs/location`](docs/location/index.html), served by GitHub Pages). It hands the location straight to the settings page in the browser and does not send it anywhere else. During the first setup the phone has no internet, so the button is not available there.

**Factory reset:** at the bottom of the settings page. After a confirmation it erases all settings (Wi-Fi, location, OpenSky account, page language) and the device restarts with the setup Wi-Fi. The setup Wi-Fi gets a new password, so scan the QR code again.

### OpenSky account (recommended)

Create an account at opensky-network.org, then generate credentials under **Account → API Client → Create Credential** and download `credentials.json`. Choose this file on the settings page (on a computer you can also drag it in); the page reads `clientId` and `clientSecret` directly in the browser. The client ID is named `<login>-api-client`, and the login may be an email address. If the suffix `-api-client` is missing, it is added. You can still enter the credentials by hand.

If the file picker does not open in the iPhone sign-in window, open the page in Safari at `http://192.168.4.1` or `http://deskradar.local`.

| Access | Daily quota | Update interval for a range up to about 200 km |
|---|---|---|
| without account | 400 credits | about every 4 min |
| with account | 4,000 credits | about every 25 s |

The interval is calculated from the size of the requested area, with a 10 % reserve, so that the quota lasts for 24 hours. Above about 200 km each request costs 2 credits, which halves the update rate. If the limit is reached anyway (HTTP 429), the device waits for the time given by OpenSky and shows this on the display.

## ESP32-C3 Super Mini: Wi-Fi does not connect

The antenna of the Super Mini is poorly matched; at full transmit power, connections often drop. The sketch therefore sets the transmit power to 8.5 dBm (`applyTxPower()`), which is enough on a desk.

## For developers

The program is the same in both folders. Only `display_size.h` differs; it defines the display. Make changes in the 2.1" folder, then run `python Tools/sync_code.py` to copy them to the 1.28" folder. With `--check` the script only reports whether both match.

The helper page for the location needs GitHub Pages (*Settings → Pages → Deploy from a branch → `main`, `/docs`*). If you run your own copy, change `LOCATION_PAGE` in `setup_page.h`.

`node Tools/build_guide_pdf.js <Build_Guide.html>` recreates the PDF of a guide.

Compiled with ESP32 core **2.0.17**. The radar image uses 16 fixed colors (4 bits per pixel) and so needs 65 KB of RAM on the 2.1" display instead of 130 KB (29 KB on the 1.28"). At 8 bits, the ESP32-C3 would not have enough memory left for Wi-Fi and TLS. The frame rate is at most 15 frames per second on the 2.1" display, because a full frame takes about 40 ms over SPI, and at most 25 on the 1.28".

## Origin

Flight data comes from the [OpenSky Network API](https://opensky-network.org/), routes from [adsbdb.com](https://www.adsbdb.com/). The firmware is based on `code V8` from [arvis91/deskradar](https://github.com/arvis91/deskradar) by GeGeLv. The case shape follows the model "Desk radar (flightradar) V9 Final" by GeGe on [Printables](https://www.printables.com/model/1734549-desk-radar-flightradar-v9-final).

## License

- **Case and build guides** (`3D/`, `Build_Guide_*`): [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), © 2026 mschmidi.
- **Program**: our own changes and the scripts in `Tools/` are under the [MIT License](LICENSE). Rights in the parts taken from [arvis91/deskradar](https://github.com/arvis91/deskradar) remain with the original author. The original does not state a license; if you want to reuse the program, it is best to ask there.

## Changes compared to the original (`code V8`)

**Security**
- The setup Wi-Fi has a random password instead of being open.
- Stored passwords and the client secret are never written into the settings page. In the original, anyone on the setup Wi-Fi could read the secret in the page source without a PIN.
- Wi-Fi names are escaped for display in HTML, credentials are URL-encoded at login.
- Captive portal: the settings page opens by itself on the phone.
- The previously fixed device PIN is optional (`DEVICE_PIN`).
- Optionally, a root CA can be entered (`OPENSKY_ROOT_CA`). Without it, the TLS certificate is not verified, same as in the original.

**Stability**
- The request interval follows the daily quota. The original used it up after about 12 hours.
- HTTP 429 evaluates `X-Rate-Limit-Retry-After-Seconds`; other errors lead to an increasing wait (up to 5 min).
- The API response is read and filtered as a stream instead of being loaded into RAM as a `String`. Parse errors are detected.
- Networking and requests run in their own FreeRTOS task (on core 0 of the dual-core ESP32). The animation no longer stutters during requests. On the single-core ESP32-C3 it may pause briefly while connecting.
- The token is checked without a `millis()` overflow; before, this caused problems after 49 days.
- Redirects (HTTP 308) are followed correctly.

**Display**
- The **30 nearest** aircraft are shown instead of the first 30 in the API list.
- Aircraft on the ground can be hidden.
- `geo_altitude` is used when the altitude is missing; without a callsign, the ICAO address is shown.
- The range rings match the range and are labelled (km or nm).
- Labels no longer overlap; nearby aircraft take priority. At the right edge, labels are placed on the left.
- With the radar sweep on, targets only fade and no longer disappear for half a turn.
- Errors and limits appear as a status line on the display.

**Setup (new)**
- Wi-Fi QR code instead of a password on the display.
- Redesigned settings page (`setup_page.h`): light/dark, Wi-Fi list with signal strength, coordinates in one field, range slider showing the update interval, upload of `credentials.json`.
- Settings page in German and English, with a factory reset. The translations are in one table in `setup_page.h`; the texts on the round display are English.
- The page is sent straight from flash instead of being copied into RAM first.
- Settings available on the home Wi-Fi at any time at `http://deskradar.local` (mDNS). Saving requires a custom request header so that other websites cannot change anything.

**Flight routes (new)**
- The planned route is shown below the callsign, e.g. `ZRH → LHR`, from [adsbdb.com](https://www.adsbdb.com/). It is only requested for airline callsigns (3 letters + number), at most every 1.5 s in the pauses between OpenSky requests. Up to 64 routes are cached for 6 hours.
- This is the planned route for the callsign; it may differ if a flight is diverted. Private, rescue and military flights usually have no route.

Stored settings are compatible with the original V8. A device that is already set up keeps its Wi-Fi, location and credentials.
