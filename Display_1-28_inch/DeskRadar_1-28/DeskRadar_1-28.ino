/*
   DeskRadar - desktop flight radar (ESP32 + round display, 2.1" GC9B72 or 1.28" GC9A01)

   Based on "code V8" by arvis91 / GeGeLv
   (https://github.com/arvis91/deskradar), reworked:

     - The request interval is calculated from the daily OpenSky quota
       (the original hit the limit after ~12 h); HTTP 429 evaluates the
       X-Rate-Limit-Retry-After-Seconds header.
     - Setup Wi-Fi with a random password (shown as a Wi-Fi QR code on the
       display, scan it with the phone camera), captive portal (the page
       opens by itself), stored passwords/secrets are never written into
       the HTML, Wi-Fi names are HTML-escaped.
     - Modern setup page (setup_page.h), OpenSky credentials via the
       credentials.json file. On the home Wi-Fi it is always available at
       http://deskradar.local (or the IP address). The page is available in
       German and English and can reset the device to factory settings.
     - Flight route (e.g. ZRH -> LHR) below the callsign, from adsbdb.com.
     - The API response is streamed and parsed with a filter, parse errors
       are detected.
     - Networking runs in its own FreeRTOS task on core 0, so the animation
       no longer stutters during requests.
     - The 30 NEAREST aircraft are shown, aircraft on the ground can be
       hidden, geo_altitude as altitude fallback, missing callsign ->
       ICAO24 address.
     - Range rings match the display and are labelled, labels no longer
       overlap.
     - No more millis() overflow problem with the token (49 days).
     - Errors/limits are shown on the display.

   Stored settings (Preferences "radar-config") are compatible with the
   original V8; a device that is already set up keeps its data.

   Runs on ESP32-WROOM/ESP32U and ESP32-C3 (e.g. "ESP32-C3 Super Mini").

   Requires: ESP32 Arduino core, ArduinoJson >= 7, LovyanGFX >= 1.2.28
   (display selection, pins and settings: see display.h).
*/
#include <WiFi.h>
#include <esp_wifi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <math.h>
#include <qrcode.h>   // QR code generator from the ESP32 core (no extra library needed)
#include "display.h"     // display driver and pins (own tab)
#include "setup_page.h"  // setup page (own tab)

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------
// The display pins and the backlight pin are defined in display.h.
// BOOT button: hold for 3 s = settings mode
#if CONFIG_IDF_TARGET_ESP32C3
const int SETTINGS_BUTTON_PIN = 9;   // ESP32-C3 Super Mini
#else
const int SETTINGS_BUTTON_PIN = 0;   // ESP32-WROOM / ESP32U DevKit
#endif

// ---------------------------------------------------------------------------
// Security
// ---------------------------------------------------------------------------
// The setup Wi-Fi is protected by a random password that is shown only on the
// display. An additional PIN is therefore optional ("" = no PIN).
const char* DEVICE_PIN = "";
const char* AP_SSID    = "DeskRadar-Setup";
const char* MDNS_NAME  = "deskradar";   // settings on the home Wi-Fi: http://deskradar.local

// Root certificate (PEM) for opensky-network.org. With nullptr the certificate
// is NOT verified, same as in the original. To secure the connection, enter the
// root CA of the OpenSky servers here (can be viewed in a browser).
const char* OPENSKY_ROOT_CA = nullptr;

// ---------------------------------------------------------------------------
// OpenSky quota (see https://openskynetwork.github.io/opensky-api/rest.html)
// ---------------------------------------------------------------------------
const long  CREDITS_PER_DAY_AUTH  = 4000;  // signed-in user
const long  CREDITS_PER_DAY_GUEST = 400;   // anonymous
const float BUDGET_SAFETY         = 1.10;  // 10 % reserve
const unsigned long MIN_POLL_MS   = 10000; // OpenSky provides new data every 5-10 s at most
const float MIN_RANGE_KM          = 5.0;
const float MAX_RANGE_KM          = 250.0; // larger areas = more RAM + more credits

// ---------------------------------------------------------------------------
// Display
// ---------------------------------------------------------------------------
const int   CX = SCREEN_SIZE / 2, CY = SCREEN_SIZE / 2;   // radar center
const int   PLOT_R  = SCREEN_SIZE * 11 / 24;   // radius that corresponds to the configured range
const int   BEZEL_R = CX - (SCREEN_SIZE > 240 ? 3 : 2);   // outer edge
const int   MAX_TARGETS = 30;
const float SWEEP_SPEED = 1.25;   // rotation speed of the radar sweep (rad / s, about 5 s per turn)
const float SWEEP_TRAIL = 1.08;   // length of the afterglow (rad)
const int   MIN_FADE    = 50;     // minimum brightness of the targets while the sweep is on

#if DISPLAY_TYPE == DISPLAY_GC9B72
const unsigned long FRAME_MS = 66;                          // ~15 FPS (a full frame takes about 40 ms over SPI alone)
const lgfx::IFont* const FONT_SMALL = &fonts::DejaVu12;     // radar labels
const lgfx::IFont* const FONT_TEXT  = &fonts::DejaVu18;     // status screens
const int LINE_H        = 13;                               // line height of FONT_SMALL
const int TEXT_MID      = 6;                                // middle of the letters, measured from the top
const int ROUTE_ARROW_W = 11;                               // width of the route arrow including spacing
#else
const unsigned long FRAME_MS = 40;                          // ~25 FPS
const lgfx::IFont* const FONT_SMALL = &fonts::Font0;
const lgfx::IFont* const FONT_TEXT  = &fonts::Font2;
const int LINE_H        = 10;
const int TEXT_MID      = 3;
const int ROUTE_ARROW_W = 9;
#endif
const int LABEL_MAX_DY = px(150);                           // maximum distance of labels above/below the center

// The radar image (sprite) has 16 fixed colors at 4 bits per pixel: 65 KB on the 2.1"
// display instead of 130 KB at 8 bits. The ESP32-C3 has no more RAM to spare next to Wi-Fi and TLS.
// Drawing into the sprite uses these color numbers, not the TFT_... colors.
const int COL_BLACK  = 0;
const int COL_GREEN1 = 1;                 // 1..9 = green, dark to bright
const int COL_GREEN  = 9;
const int COL_GRID   = 3;                 // rings and axes
const int COL_DIM    = 5;                 // subtle text
const int COL_WHITE1 = 10;                // 10..14 = gray to white (aircraft)
const int COL_WHITE  = 14;
const int COL_ORANGE = 15;

// ---------------------------------------------------------------------------
// Flight routes (origin -> destination) from adsbdb.com, e.g. "ZRH -> LHR" below the callsign.
// OpenSky does not know the destination of flights in progress; adsbdb provides the planned
// route for the callsign (good for scheduled flights, not for private/military flights).
// ---------------------------------------------------------------------------
const int           ROUTE_CACHE_SIZE    = 64;
const unsigned long ROUTE_LOOKUP_GAP_MS = 1500;                    // at most 1 request / 1.5 s
const unsigned long ROUTE_TTL_MS        = 6UL * 3600UL * 1000UL;   // keep a route for 6 h
const unsigned long ROUTE_RETRY_MS      = 5UL * 60UL * 1000UL;     // after a connection error

// ---------------------------------------------------------------------------
// Data types & global state
// ---------------------------------------------------------------------------
struct Target {
  int16_t x, y;
  float   angle;       // angle as seen from the radar center (for fading)
  float   heading;     // flight direction (for the triangle)
  bool    hasHeading;
  char    callsign[9];
  char    details[20];
  char    from[5];     // route (IATA code, e.g. "ZRH"); empty = unknown
  char    to[5];
};

// Cache for flight routes (used only in the network task)
enum RouteState : uint8_t { ROUTE_EMPTY, ROUTE_OK, ROUTE_NONE, ROUTE_ERROR };
struct RouteEntry {
  char          callsign[9];
  char          from[5], to[5];
  RouteState    state;
  unsigned long fetchedAt;
};

// Rectangle for the label collision check. Has to be up here because the
// Arduino IDE puts function prototypes (e.g. for overlaps()) at the top of the file.
struct Box { int16_t x, y, w, h; };

struct Config {
  float  lat, lon, rangeKm;
  bool   sweep, metric, hideGround;
  String ssid, pass;
  String clientId, clientSecret;   // empty = anonymous access
  String lang;                     // language of the settings page ("de"/"en"), empty = browser language
} cfg;

RadarDisplay tft;
LGFX_Sprite  spr(&tft);
Preferences preferences;
WebServer   server(80);
DNSServer   dnsServer;

bool   portalMode  = false;
bool   needsReboot = false;
bool   factoryReset = false;       // also erase the settings of the Wi-Fi driver before the restart
String wifiNetsJson = "[]";   // Wi-Fi networks found, for the setup page
unsigned long lastScanStart = 0;   // background scan on the home Wi-Fi
String apPassword  = "";

// Bounding box & interval
String lamin, lomin, lamax, lomax;
unsigned long pollIntervalMs = 60000;

// OpenSky token (used only in the network task)
String        accessToken = "";
unsigned long tokenObtainedAt = 0;
unsigned long tokenLifetimeMs = 0;

// Data shared between the network task (core 0) and the display (core 1)
SemaphoreHandle_t dataMutex;
Target sharedTargets[MAX_TARGETS];
int    sharedCount   = 0;
bool   sharedNew     = false;
bool   sharedFetched = false;  // at least one successful request
char   sharedStatus[48] = "Loading data...";

RouteEntry routeCache[ROUTE_CACHE_SIZE];

// Used only by the display
Target targets[MAX_TARGETS];
int    numTargets = 0;
char   statusText[48] = "";
bool   firstFetchDone = false;
unsigned long firstFetchTime = 0;
float  sweepAngle = 0.0;
unsigned long lastDrawTime = 0;

// ---------------------------------------------------------------------------
// Helper functions
// ---------------------------------------------------------------------------
void setStatus(const char* msg) {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool changed = strcmp(sharedStatus, msg) != 0;
  strlcpy(sharedStatus, msg, sizeof(sharedStatus));
  xSemaphoreGive(dataMutex);
  if (changed) Serial.println(msg[0] ? msg : "Status: OK");
}

String urlEncode(const String& in) {
  const char* hex = "0123456789ABCDEF";
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    uint8_t c = in[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}

void updateStatusScreen(const String& line1, const String& line2, uint16_t color) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawCentreString(line1, CX, px(150), FONT_TEXT);
  tft.drawCentreString(line2, CX, px(185), FONT_TEXT);
}

void setupTls(WiFiClientSecure& client) {
  if (OPENSKY_ROOT_CA) client.setCACert(OPENSKY_ROOT_CA);
  else                 client.setInsecure();
}

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------
void calculateBoundingBox() {
  float dLat = cfg.rangeKm / 111.1;
  float dLon = cfg.rangeKm / (111.1 * cos(cfg.lat * PI / 180.0));
  lamin = String(cfg.lat - dLat, 4);
  lamax = String(cfg.lat + dLat, 4);
  lomin = String(cfg.lon - dLon, 4);
  lomax = String(cfg.lon + dLon, 4);

  // Credits per request, depending on the area of the bounding box (square degrees)
  float area = (2 * dLat) * (2 * dLon);
  int credits = area <= 25 ? 1 : area <= 100 ? 2 : area <= 400 ? 3 : 4;
  long budget = cfg.clientId.length() > 0 ? CREDITS_PER_DAY_AUTH : CREDITS_PER_DAY_GUEST;
  pollIntervalMs = (unsigned long)ceil(86400000.0 * credits * BUDGET_SAFETY / budget);
  if (pollIntervalMs < MIN_POLL_MS) pollIntervalMs = MIN_POLL_MS;

  Serial.printf("Bounding box %.2f square degrees, %d credit(s)/request, interval %lu s\n",
                area, credits, pollIntervalMs / 1000);
}

void loadConfiguration() {
  preferences.begin("radar-config", true);
  cfg.lat        = preferences.getFloat("lat", 56.9236);   // default: Riga (same as the original)
  cfg.lon        = preferences.getFloat("lon", 23.9711);
  cfg.rangeKm    = constrain(preferences.getFloat("range", 50.0), MIN_RANGE_KM, MAX_RANGE_KM);
  cfg.sweep      = preferences.getBool("sweep", true);
  cfg.metric     = preferences.getBool("metric", true);
  cfg.hideGround = preferences.getBool("hide_ground", true);
  cfg.ssid       = preferences.getString("ssid", "");
  cfg.pass       = preferences.getString("pass", "");
  if (preferences.getString("api_type", "guest") == "auth") {
    cfg.clientId     = preferences.getString("client_id", "");
    cfg.clientSecret = preferences.getString("client_secret", "");
  }
  cfg.lang   = preferences.getString("lang", "");
  apPassword = preferences.getString("ap_pass", "");
  preferences.end();

  calculateBoundingBox();
}

// ---------------------------------------------------------------------------
// Setup portal
// ---------------------------------------------------------------------------
// ESP32-C3 Super Mini: the antenna is poorly matched. At full transmit
// power, Wi-Fi connections often fail (phone cannot find or join the setup
// Wi-Fi, home Wi-Fi does not connect). 8.5 dBm is enough on a desk.
// Has to be set after every WiFi.mode().
void applyTxPower() {
#if CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
}

// Builds the Wi-Fi list for the page from the result of WiFi.scanNetworks()
void buildNetsJson(int n) {
  JsonDocument nets;
  JsonArray list = nets.to<JsonArray>();
  for (int i = 0; i < n; ++i) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    int  rssi = WiFi.RSSI(i);
    bool dup  = false;
    for (JsonObject o : list) {             // duplicates (mesh): keep the strongest signal
      if (ssid == o["s"].as<const char*>()) {
        if (rssi > o["r"].as<int>()) o["r"] = rssi;
        dup = true;
        break;
      }
    }
    if (dup) continue;
    JsonObject o = list.add<JsonObject>();
    o["s"] = ssid;
    o["r"] = rssi;
    o["l"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;   // password protected
  }
  WiFi.scanDelete();
  wifiNetsJson = "";
  serializeJson(nets, wifiNetsJson);
}

// Setup mode: blocking scan before the setup Wi-Fi starts
void runNetworkScan() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  applyTxPower();
  WiFi.disconnect();
  delay(100);

  int n = WiFi.scanNetworks();
  Serial.printf("Portal: %d network(s) found\n", n);
  buildNetsJson(n);
}

// Home Wi-Fi: start a scan in the background (the connection stays up),
// loop() picks up the result with pollNetworkScan()
void startBackgroundScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  if (lastScanStart != 0 && millis() - lastScanStart < 60000) return;  // at most once per minute
  lastScanStart = millis();
  WiFi.scanNetworks(true);
}

void pollNetworkScan() {
  int n = WiFi.scanComplete();
  if (n >= 0) buildNetsJson(n);
}

void ensureApPassword() {
  if (apPassword.length() >= 8) return;
  const char* alphabet = "abcdefghjkmnpqrstuvwxyz23456789";  // without characters that are easy to mix up
  apPassword = "";
  for (int i = 0; i < 10; i++) apPassword += alphabet[esp_random() % strlen(alphabet)];
  preferences.begin("radar-config", false);
  preferences.putString("ap_pass", apPassword);
  preferences.end();
}

void handleRoot() {
  // Insert the current settings into the page as JSON (setup_page.h, "__CFG__")
  preferences.begin("radar-config", true);
  bool configured = preferences.getBool("configured", false);
  preferences.end();

  JsonDocument doc;
  doc["ssid"]       = cfg.ssid;
  doc["hasPass"]    = cfg.pass.length() > 0;
  if (configured) { doc["lat"] = cfg.lat; doc["lon"] = cfg.lon; }
  else            { doc["lat"] = nullptr; doc["lon"] = nullptr; }  // new device: leave the field empty
  doc["range"]      = (int)cfg.rangeKm;
  doc["minRange"]   = (int)MIN_RANGE_KM;
  doc["maxRange"]   = (int)MAX_RANGE_KM;
  doc["sweep"]      = cfg.sweep;
  doc["metric"]     = cfg.metric;
  doc["hideGround"] = cfg.hideGround;
  doc["clientId"]   = cfg.clientId;          // the secret is never sent to the page
  doc["lang"]       = cfg.lang;
  doc["pin"]        = strlen(DEVICE_PIN) > 0;
  doc["nets"]       = serialized(wifiNetsJson);
  doc["mode"]       = portalMode ? "setup" : "home";
  doc["host"]       = String(MDNS_NAME) + ".local";

  if (!portalMode) startBackgroundScan();   // refresh the list for the page

  String json;
  serializeJson(doc, json);
  json.replace("<", "\\u003c");             // make "</script>" in Wi-Fi names harmless

  // Send the page straight from flash. A copy in RAM (about 40 KB in one piece)
  // would be tight on the ESP32-C3 next to the radar image and TLS.
  const char*  mark = strstr(SETUP_PAGE, "__CFG__");
  const char*  tail = mark + strlen("__CFG__");
  const size_t headLen = mark - SETUP_PAGE, tailLen = strlen(tail);
  server.setContentLength(headLen + json.length() + tailLen);
  server.send(200, "text/html; charset=utf-8", "");
  server.sendContent_P(SETUP_PAGE, headLen);
  server.sendContent(json);
  server.sendContent_P(tail, tailLen);
}

// Reload the Wi-Fi list (home Wi-Fi: the background scan takes a few seconds)
void handleNets() {
  bool scanning = WiFi.scanComplete() == WIFI_SCAN_RUNNING;
  server.send(200, "application/json", "{\"scanning\":" + String(scanning ? "true" : "false") +
                                       ",\"nets\":" + wifiNetsJson + "}");
}

// The page saves via fetch() and shows the response itself
void sendError(const String& msg) {
  server.send(400, "text/plain; charset=utf-8", msg);
}

// Otherwise another website could change settings through a form.
// Only our own page can set this header (browsers block it for other sites).
bool fromOwnPage() {
  if (server.header("X-DeskRadar") == "1") return true;
  sendError("Invalid request");
  return false;
}

bool pinOk() {
  if (strlen(DEVICE_PIN) == 0 || server.arg("pin") == DEVICE_PIN) return true;
  sendError("Wrong PIN");
  return false;
}

// Remember the language of the settings page (no restart needed)
void handleLang() {
  if (!fromOwnPage()) return;
  String lang = server.arg("lang");
  if (lang != "de" && lang != "en") { sendError("Invalid request"); return; }
  cfg.lang = lang;
  preferences.begin("radar-config", false);
  preferences.putString("lang", lang);
  preferences.end();
  server.send(200, "text/plain; charset=utf-8", "ok");
}

// Factory reset: erase all stored settings, including the password of the
// setup Wi-Fi (a new one is generated). After the restart the setup starts.
void handleReset() {
  if (!fromOwnPage() || !pinOk()) return;
  preferences.begin("radar-config", false);
  bool ok = preferences.clear();
  preferences.end();
  if (!ok) { sendError("The reset failed, please try again"); return; }

  server.send(200, "text/plain; charset=utf-8", "ok");
  Serial.println("Factory reset: all settings erased");
  updateStatusScreen("FACTORY RESET", "Restarting...", TFT_GREEN);
  factoryReset = true;
  needsReboot  = true;
}

void handleSave() {
  if (!fromOwnPage() || !pinOk()) return;

  float lat   = server.arg("lat").toFloat();
  float lon   = server.arg("lon").toFloat();
  float range = server.arg("range").toFloat();
  if (lat < -90 || lat > 90 || lon < -180 || lon > 180) { sendError("Invalid coordinates"); return; }
  if (range < MIN_RANGE_KM || range > MAX_RANGE_KM)     { sendError("Invalid range"); return; }

  // Wi-Fi: empty field = keep the stored values
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.length() == 0 && cfg.ssid.length() == 0) { sendError("Please choose a Wi-Fi network"); return; }
  if (ssid.length() > 0 && pass.length() == 0 && ssid == cfg.ssid) pass = cfg.pass;

  // OpenSky: normalize the client ID, empty secret = keep the stored one
  String oid = server.arg("oid");
  String sec = server.arg("osec");
  oid.trim(); sec.trim();
  // Client IDs are named "<login>-api-client" - the login may be an email address
  if (oid.length() > 0 && !oid.endsWith("-api-client")) oid += "-api-client";
  if (oid.length() > 0 && sec.length() == 0) {
    if (oid == cfg.clientId && cfg.clientSecret.length() > 0) sec = cfg.clientSecret;
    else { sendError("The OpenSky client secret is missing"); return; }
  }

  preferences.begin("radar-config", false);
  preferences.putFloat("lat", lat);
  preferences.putFloat("lon", lon);
  preferences.putFloat("range", range);
  preferences.putBool("sweep", server.hasArg("sweep"));
  preferences.putBool("metric", server.hasArg("metric"));
  preferences.putBool("hide_ground", server.hasArg("hideground"));
  if (ssid.length() > 0) {
    preferences.putString("ssid", ssid);
    preferences.putString("pass", pass);
  }
  if (oid.length() > 0) {
    preferences.putString("api_type", "auth");
    preferences.putString("client_id", oid);
    preferences.putString("client_secret", sec);
  } else {
    preferences.putString("api_type", "guest");
    preferences.putString("client_id", "");
    preferences.putString("client_secret", "");
  }
  preferences.putBool("configured", true);
  preferences.end();

  server.send(200, "text/plain; charset=utf-8", "ok");
  needsReboot = true;
}

void handleNotFound() {
  if (!portalMode) { server.send(404, "text/plain", "Not found"); return; }
  // Captive portal: redirect any other URL (e.g. /generate_204) to the setup page
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

void startWebServer() {
  const char* headerKeys[] = { "X-DeskRadar" };
  server.collectHeaders(headerKeys, 1);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/nets", HTTP_GET, handleNets);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/lang", HTTP_POST, handleLang);
  server.on("/reset", HTTP_POST, handleReset);
  server.onNotFound(handleNotFound);
  server.begin();
}

// Home Wi-Fi: settings page at http://deskradar.local (and at the IP address)
void startHomeWebServer() {
  // Note: do not enable IPv6 - the web server of ESP32 core 2.0.x only listens
  // on IPv4, so devices that resolve "deskradar.local" via IPv6 cannot reach it.
  if (MDNS.begin(MDNS_NAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("Settings: http://%s.local  or  http://%s\n", MDNS_NAME, WiFi.localIP().toString().c_str());
  } else {
    Serial.println("mDNS could not be started");
  }
  startWebServer();
  // No Wi-Fi scan at startup: it disturbs the first OpenSky request.
  // The scan only runs once someone opens the settings page.
}

// --- Wi-Fi QR code ----------------------------------------------------------
// Standard format "WIFI:T:WPA;S:<name>;P:<password>;;" - recognized by the camera
// app on iPhone and Android ("Join network"). The settings page then opens
// by itself (captive portal).
const int QR_CY     = px(177);   // center of the QR code
const int QR_MAX_PX = px(210);   // max. edge length including the white border (fits the round display)
const int QR_QUIET  = 2;     // white border in modules

String wifiQrEscape(const String& in) {
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') out += '\\';
    out += c;
  }
  return out;
}

// Called by esp_qrcode_generate() while the code is in memory
void drawQrCallback(esp_qrcode_handle_t qr) {
  int size  = esp_qrcode_get_size(qr);
  int total = size + 2 * QR_QUIET;
  int scale = max(1, QR_MAX_PX / total);
  int side  = total * scale;
  int x0    = CX - side / 2;
  int y0    = QR_CY - side / 2;

  tft.fillRect(x0, y0, side, side, TFT_WHITE);
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      if (esp_qrcode_get_module(qr, x, y)) {
        tft.fillRect(x0 + (x + QR_QUIET) * scale, y0 + (y + QR_QUIET) * scale, scale, scale, TFT_BLACK);
      }
    }
  }
}

bool drawWifiQrScreen() {
  String payload = "WIFI:T:WPA;S:" + wifiQrEscape(AP_SSID) + ";P:" + wifiQrEscape(apPassword) + ";;";

  esp_qrcode_config_t qrCfg = ESP_QRCODE_CONFIG_DEFAULT();
  qrCfg.display_func       = drawQrCallback;
  qrCfg.max_qrcode_version = 10;
  qrCfg.qrcode_ecc_level   = ESP_QRCODE_ECC_MED;   // a bit more robust when photographed
  if (esp_qrcode_generate(&qrCfg, payload.c_str()) != ESP_OK) return false;

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("SETTINGS", CX, px(48), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("Scan with phone camera", CX, px(288), FONT_SMALL);
  tft.drawCentreString(WiFi.softAPIP().toString(), CX, px(306), FONT_SMALL);
  return true;
}

// Fallback: Wi-Fi name and password as text
void drawWifiTextScreen() {
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("SETTINGS", CX, px(82), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("Wi-Fi:", CX, px(124), FONT_TEXT);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString(AP_SSID, CX, px(148), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("Password:", CX, px(186), FONT_TEXT);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString(apPassword, CX, px(210), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString(WiFi.softAPIP().toString(), CX, px(254), FONT_TEXT);
}

void startPortal() {
  portalMode = true;
  updateStatusScreen("WI-FI SCAN...", "", TFT_GREEN);
  Serial.println("Portal: scanning for networks...");
  runNetworkScan();
  Serial.println("Portal: scan finished");
  ensureApPassword();

  WiFi.mode(WIFI_AP);
  bool apOk = WiFi.softAP(AP_SSID, apPassword.c_str());
  applyTxPower();
  Serial.printf("Portal: softAP %s\n", apOk ? "ok" : "FAILED");
  delay(100);
  dnsServer.start(53, "*", WiFi.softAPIP());

  startWebServer();

  tft.fillScreen(TFT_BLACK);
  if (!drawWifiQrScreen()) drawWifiTextScreen();  // text only if the QR code fails
}

// ---------------------------------------------------------------------------
// OpenSky (runs in the network task)
// ---------------------------------------------------------------------------
bool tokenValid() {
  return accessToken.length() > 0 && (millis() - tokenObtainedAt) < tokenLifetimeMs;
}

bool refreshOpenSkyToken() {
  WiFiClientSecure client;
  setupTls(client);
  HTTPClient http;
  http.setTimeout(15000);
  if (!http.begin(client, "https://auth.opensky-network.org/auth/realms/opensky-network/protocol/openid-connect/token")) {
    return false;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int code = http.POST("grant_type=client_credentials&client_id=" + urlEncode(cfg.clientId) +
                       "&client_secret=" + urlEncode(cfg.clientSecret));
  bool ok = false;
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString())) {
      accessToken = doc["access_token"] | "";
      long expiresIn = doc["expires_in"] | 1800;
      if (expiresIn < 120) expiresIn = 120;
      tokenObtainedAt = millis();
      tokenLifetimeMs = (unsigned long)(expiresIn - 60) * 1000UL;
      ok = accessToken.length() > 0;
    }
  } else {
    Serial.printf("Token error: HTTP %d\n", code);
  }
  http.end();
  return ok;
}

void formatDetails(char* buf, size_t len, JsonArray plane) {
  bool onGround = plane[8] | false;
  char alt[10];
  if (onGround) {
    strlcpy(alt, "GND", sizeof(alt));
  } else if (!plane[7].isNull() || !plane[13].isNull()) {
    float m = !plane[7].isNull() ? plane[7].as<float>() : plane[13].as<float>();
    if (cfg.metric) snprintf(alt, sizeof(alt), "%dm",  (int)m);
    else            snprintf(alt, sizeof(alt), "%dft", (int)(m * 3.28084));
  } else {
    strlcpy(alt, "---", sizeof(alt));
  }

  if (plane[9].isNull()) {
    snprintf(buf, len, "%s", alt);
  } else {
    float ms = plane[9].as<float>();
    if (cfg.metric) snprintf(buf, len, "%s %dkm/h", alt, (int)(ms * 3.6));
    else            snprintf(buf, len, "%s %dkt",   alt, (int)(ms * 1.94384));
  }
}

void processStates(JsonArray states) {
  Target cand[MAX_TARGETS];
  float  dist[MAX_TARGETS];
  int    count = 0;
  float  cosLat = cos(cfg.lat * PI / 180.0);

  for (JsonArray plane : states) {
    if (plane[5].isNull() || plane[6].isNull()) continue;
    if (cfg.hideGround && (plane[8] | false)) continue;

    float lat = plane[6].as<float>();
    float lon = plane[5].as<float>();
    float dY  = (lat - cfg.lat) * 111.1;
    float dX  = (lon - cfg.lon) * 111.1 * cosLat;
    float r   = sqrt(dX * dX + dY * dY);
    if (r > cfg.rangeKm) continue;

    // Keep only the MAX_TARGETS nearest
    int slot;
    if (count < MAX_TARGETS) {
      slot = count++;
    } else {
      slot = 0;
      for (int i = 1; i < MAX_TARGETS; i++) if (dist[i] > dist[slot]) slot = i;
      if (r >= dist[slot]) continue;
    }

    Target& t = cand[slot];
    dist[slot] = r;
    float a = atan2(dX, dY);
    if (a < 0) a += 2 * PI;
    t.angle = a;
    t.x = CX + (int16_t)lroundf(r / cfg.rangeKm * PLOT_R * sin(a));
    t.y = CY - (int16_t)lroundf(r / cfg.rangeKm * PLOT_R * cos(a));
    t.hasHeading = !plane[10].isNull();
    t.heading    = t.hasHeading ? plane[10].as<float>() : 0.0;

    String cs = plane[1].isNull() ? String("") : plane[1].as<String>();
    cs.trim();
    if (cs.length() == 0) { cs = plane[0].as<String>(); cs.toUpperCase(); }  // ICAO24
    strlcpy(t.callsign, cs.c_str(), sizeof(t.callsign));
    formatDetails(t.details, sizeof(t.details), plane);
    applyRoute(t);
  }

  // Sort by distance (nearest first -> they get a label first)
  for (int i = 1; i < count; i++) {
    Target tt = cand[i]; float dd = dist[i]; int j = i - 1;
    while (j >= 0 && dist[j] > dd) { cand[j + 1] = cand[j]; dist[j + 1] = dist[j]; j--; }
    cand[j + 1] = tt; dist[j + 1] = dd;
  }

  xSemaphoreTake(dataMutex, portMAX_DELAY);
  memcpy(sharedTargets, cand, sizeof(Target) * count);
  sharedCount   = count;
  sharedNew     = true;
  sharedFetched = true;
  xSemaphoreGive(dataMutex);
}

// Returns: HTTP code, -100 = JSON error, other values <0 = connection error
int fetchAndMapFlights(long& retryAfterSec) {
  retryAfterSec = 0;
  WiFiClientSecure client;
  setupTls(client);
  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding -> stream can be parsed directly
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);

  String url = "https://opensky-network.org/api/states/all?lamin=" + lamin + "&lomin=" + lomin +
               "&lamax=" + lamax + "&lomax=" + lomax;
  if (!http.begin(client, url)) return -1;
  http.addHeader("User-Agent", "DeskRadar/1.0");
  if (cfg.clientId.length() > 0) http.addHeader("Authorization", "Bearer " + accessToken);

  const char* headerKeys[] = { "X-Rate-Limit-Retry-After-Seconds", "X-Rate-Limit-Remaining" };
  http.collectHeaders(headerKeys, 2);

  int code = http.GET();
  if (code == 200) {
    JsonDocument filter;
    filter["states"][0] = true;  // keep only the state vectors
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    if (err) {
      Serial.printf("JSON error: %s\n", err.c_str());
      code = -100;
    } else {
      processStates(doc["states"].as<JsonArray>());  // "states": null -> empty array
      String remaining = http.header("X-Rate-Limit-Remaining");
      if (remaining.length() > 0) Serial.printf("Credits left: %s\n", remaining.c_str());
    }
  } else if (code == 429) {
    retryAfterSec = http.header("X-Rate-Limit-Retry-After-Seconds").toInt();
  }
  http.end();
  return code;
}

// Runs one request cycle and returns the wait until the next one in ms
unsigned long fetchCycle() {
  static unsigned long errorBackoff = 15000;
  char msg[48];

  if (cfg.clientId.length() > 0 && !tokenValid()) {
    setStatus("Signing in...");
    if (!refreshOpenSkyToken()) {
      setStatus("OpenSky login failed");
      return 60000;
    }
  }

  long retryAfter = 0;
  int code = fetchAndMapFlights(retryAfter);

  if (code == 200) {
    errorBackoff = 15000;
    setStatus("");
    return pollIntervalMs;
  }
  if (code == 401 && cfg.clientId.length() > 0) {
    accessToken = "";  // get a new token on the next attempt
    setStatus("OpenSky: not authorized");
    unsigned long wait = errorBackoff;
    errorBackoff = min(errorBackoff * 2, 300000UL);
    return wait;
  }
  if (code == 429) {
    unsigned long waitMs = retryAfter > 0 ? (unsigned long)retryAfter * 1000UL : 15UL * 60UL * 1000UL;
    unsigned long mins = (waitMs + 59999UL) / 60000UL;
    if (mins >= 120) snprintf(msg, sizeof(msg), "Limit reached - wait %lu h", (mins + 59) / 60);
    else             snprintf(msg, sizeof(msg), "Limit reached - wait %lu min", mins);
    setStatus(msg);
    return waitMs;
  }

  if (code == -100) snprintf(msg, sizeof(msg), "Response too big/invalid");
  else if (code < 0) snprintf(msg, sizeof(msg), "No connection (%d)", code);
  else               snprintf(msg, sizeof(msg), "API error %d", code);
  setStatus(msg);
  unsigned long wait = errorBackoff;
  errorBackoff = min(errorBackoff * 2, 300000UL);  // max. 5 min
  return wait;
}

// --- Flight routes ----------------------------------------------------------
// Airline callsigns only: 3 letters (ICAO code) + flight number,
// e.g. SWR123, EZY12AB. adsbdb does not know registrations (HBXYZ) or ICAO24 addresses.
bool looksLikeAirlineCallsign(const char* cs) {
  if (strlen(cs) < 4) return false;
  for (int i = 0; i < 3; i++) if (!isupper((unsigned char)cs[i])) return false;
  return isdigit((unsigned char)cs[3]);
}

RouteEntry* findRoute(const char* cs) {
  for (RouteEntry& e : routeCache) {
    if (e.state != ROUTE_EMPTY && strcmp(e.callsign, cs) == 0) return &e;
  }
  return nullptr;
}

bool routeFresh(const RouteEntry* e) {
  unsigned long age = millis() - e->fetchedAt;
  return age < (e->state == ROUTE_ERROR ? ROUTE_RETRY_MS : ROUTE_TTL_MS);
}

// Use a free slot or the oldest entry
RouteEntry* allocRoute(const char* cs) {
  RouteEntry* slot = nullptr;
  for (RouteEntry& e : routeCache) {
    if (e.state == ROUTE_EMPTY) { slot = &e; break; }
    if (!slot || millis() - e.fetchedAt > millis() - slot->fetchedAt) slot = &e;
  }
  memset(slot, 0, sizeof(*slot));
  strlcpy(slot->callsign, cs, sizeof(slot->callsign));
  return slot;
}

void applyRoute(Target& t) {
  t.from[0] = t.to[0] = '\0';
  RouteEntry* e = findRoute(t.callsign);
  if (e && e->state == ROUTE_OK) {
    strlcpy(t.from, e->from, sizeof(t.from));
    strlcpy(t.to,   e->to,   sizeof(t.to));
  }
}

// Prefer the IATA code (ZRH), otherwise the ICAO code (LSZH)
void copyAirportCode(char* dst, JsonObject airport) {
  const char* code = airport["iata_code"] | "";
  if (!code[0]) code = airport["icao_code"] | "";
  strlcpy(dst, code, 5);
}

void fetchRoute(RouteEntry* e) {
  e->from[0] = e->to[0] = '\0';
  e->fetchedAt = millis();
  e->state     = ROUTE_ERROR;

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(8000);
  if (!http.begin(client, String("https://api.adsbdb.com/v0/callsign/") + e->callsign)) return;
  http.addHeader("User-Agent", "DeskRadar/1.0");

  int code = http.GET();
  if (code == 200) {
    JsonDocument filter;
    JsonObject f = filter["response"]["flightroute"].to<JsonObject>();
    f["origin"]["iata_code"]      = true;
    f["origin"]["icao_code"]      = true;
    f["destination"]["iata_code"] = true;
    f["destination"]["icao_code"] = true;
    JsonDocument doc;
    if (!deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter))) {
      JsonObject r = doc["response"]["flightroute"];
      copyAirportCode(e->from, r["origin"]);
      copyAirportCode(e->to,   r["destination"]);
      e->state = (e->from[0] && e->to[0]) ? ROUTE_OK : ROUTE_NONE;
    }
  } else if (code == 404) {
    e->state = ROUTE_NONE;   // callsign unknown
  }
  http.end();
}

// Requests at most one missing route - nearest aircraft first
void lookupNextRoute() {
  char cs[MAX_TARGETS][9];
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  int n = sharedCount;
  for (int i = 0; i < n; i++) strlcpy(cs[i], sharedTargets[i].callsign, sizeof(cs[i]));
  xSemaphoreGive(dataMutex);

  for (int i = 0; i < n; i++) {
    if (!looksLikeAirlineCallsign(cs[i])) continue;
    RouteEntry* e = findRoute(cs[i]);
    if (e && routeFresh(e)) continue;
    if (!e) e = allocRoute(cs[i]);
    fetchRoute(e);

    if (e->state == ROUTE_OK) {
      Serial.printf("Route %s: %s -> %s\n", e->callsign, e->from, e->to);
      xSemaphoreTake(dataMutex, portMAX_DELAY);
      for (int j = 0; j < sharedCount; j++) {
        if (strcmp(sharedTargets[j].callsign, e->callsign) == 0) applyRoute(sharedTargets[j]);
      }
      sharedNew = true;
      xSemaphoreGive(dataMutex);
    }
    return;
  }
}

void networkTask(void*) {
  unsigned long lastAttempt = 0, waitMs = 0;
  unsigned long lastReconnect = 0, lastRouteLookup = 0;
  bool first = true;

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      setStatus("Wi-Fi disconnected...");
      if (millis() - lastReconnect > 15000) {
        lastReconnect = millis();
        WiFi.disconnect();
        WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
        applyTxPower();
      }
      vTaskDelay(pdMS_TO_TICKS(500));
      first = true;  // request immediately after reconnecting
      continue;
    }

    if (first || millis() - lastAttempt >= waitMs) {
      first = false;
      waitMs = fetchCycle();
      lastAttempt = millis();
    } else if (millis() - lastRouteLookup >= ROUTE_LOOKUP_GAP_MS) {
      lastRouteLookup = millis();
      lookupNextRoute();   // use the time between OpenSky requests
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

// ---------------------------------------------------------------------------
// Rendering (runs in loop() on core 1)
// ---------------------------------------------------------------------------
// Brightness (0-255) -> color number in the sprite
int greenShade(int b) { return constrain((b * 9 + 127) / 255, 0, 9); }   // 0 = black
int whiteShade(int b) { return COL_WHITE1 + constrain((b - 50 + 25) / 51, 0, 4); }

bool createRadarSprite() {
  spr.setColorDepth(lgfx::palette_4bit);
  if (!spr.createSprite(SCREEN_SIZE, SCREEN_SIZE)) return false;
  spr.setPaletteColor(COL_BLACK, 0, 0, 0);
  for (int i = 1; i <= 9; i++) spr.setPaletteColor(i, 0, 255 * i / 9, 0);
  for (int i = 0; i < 5; i++) { int v = 51 * (i + 1); spr.setPaletteColor(COL_WHITE1 + i, v, v, v); }
  spr.setPaletteColor(COL_ORANGE, 255, 160, 0);
  return true;
}

// Transfers only the visible circle (saves about 20 % of the SPI time)
void pushRadar() {
  const int STRIP = 12;
  const int R = SCREEN_SIZE / 2;
  tft.startWrite();
  for (int y = 0; y < SCREEN_SIZE; y += STRIP) {
    int dy   = y + STRIP <= R ? R - (y + STRIP) : max(0, y - R);   // row closest to the center
    int half = min(R, (int)ceilf(sqrtf(R * R - dy * dy)));
    tft.setClipRect(CX - half, y, 2 * half, STRIP);
    spr.pushSprite(0, 0);
  }
  tft.clearClipRect();
  tft.endWrite();
}

void drawRadarGrid() {
  for (int i = 1; i <= 3; i++) spr.drawCircle(CX, CY, PLOT_R * i / 3, COL_GRID);
  spr.drawCircle(CX, CY, BEZEL_R, COL_GREEN);
  if (SCREEN_SIZE > 240) spr.drawCircle(CX, CY, BEZEL_R - 1, COL_GREEN);   // same line width in mm
  spr.drawLine(CX, CY - BEZEL_R + 2, CX, CY + BEZEL_R - 2, COL_GRID);
  spr.drawLine(CX - BEZEL_R + 2, CY, CX + BEZEL_R - 2, CY, COL_GRID);
  spr.drawRect(CX - px(3), CY - px(3), px(6), px(6), COL_GREEN);

  spr.setTextColor(COL_DIM, COL_BLACK);
  spr.drawCentreString("N", CX, px(5), FONT_SMALL);
  spr.drawCentreString("S", CX, px(343), FONT_SMALL);
  spr.drawString("W", px(6), CY - px(6), FONT_SMALL);
  spr.drawString("E", px(348), CY - px(6), FONT_SMALL);

  // Ring labels (towards the south-east)
  spr.setTextColor(COL_DIM, COL_BLACK);
  for (int i = 1; i <= 3; i++) {
    float km = cfg.rangeKm * i / 3.0;
    float v  = cfg.metric ? km : km / 1.852;
    int   r  = PLOT_R * i / 3;
    String s = String((int)lroundf(v));
    if (i == 3) {   // outermost ring: label on the inside so it is not cut off
      s += cfg.metric ? "km" : "nm";
      spr.drawString(s, CX + (int)(r * 0.707) - px(4) - spr.textWidth(s, FONT_SMALL), CY + (int)(r * 0.707) - px(8), FONT_SMALL);
    } else {
      spr.drawString(s, CX + (int)(r * 0.707) + px(3), CY + (int)(r * 0.707) - px(3), FONT_SMALL);
    }
  }
}

// "ZRH -> LHR" with a drawn arrow
void drawRoute(int x, int y, const Target& t, int color) {
  spr.drawString(t.from, x, y, FONT_SMALL);
  int ax = x + spr.textWidth(t.from, FONT_SMALL) + 1;
  int ay = y + TEXT_MID;
  int len = ROUTE_ARROW_W - 3;
  spr.drawFastHLine(ax, ay, len, color);
  spr.drawLine(ax + len - 3, ay - 2, ax + len - 1, ay, color);
  spr.drawLine(ax + len - 3, ay + 2, ax + len - 1, ay, color);
  spr.drawString(t.to, ax + ROUTE_ARROW_W - 1, y, FONT_SMALL);
}

// Radar sweep with afterglow: narrow triangles, dark at the back, bright at the front
void drawSweep() {
  const int STEPS = 18;
  for (int i = STEPS - 1; i >= 0; i--) {
    int color = greenShade(255 - 255 * i / STEPS);
    float a0 = sweepAngle - SWEEP_TRAIL * i / STEPS;
    float a1 = sweepAngle - SWEEP_TRAIL * (i + 1) / STEPS;
    spr.fillTriangle(CX, CY,
                     CX + lroundf(BEZEL_R * sinf(a0)), CY - lroundf(BEZEL_R * cosf(a0)),
                     CX + lroundf(BEZEL_R * sinf(a1)), CY - lroundf(BEZEL_R * cosf(a1)), color);
  }
  spr.drawLine(CX, CY, CX + lroundf(BEZEL_R * sinf(sweepAngle)), CY - lroundf(BEZEL_R * cosf(sweepAngle)), COL_GREEN);
}

bool overlaps(const Box& a, const Box& b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

void renderRadarFrame() {
  // Take over new data from the network task (non-blocking)
  if (xSemaphoreTake(dataMutex, 0) == pdTRUE) {
    if (sharedNew) {
      memcpy(targets, sharedTargets, sizeof(Target) * sharedCount);
      numTargets = sharedCount;
      sharedNew  = false;
    }
    if (sharedFetched && !firstFetchDone) { firstFetchDone = true; firstFetchTime = millis(); }
    strlcpy(statusText, sharedStatus, sizeof(statusText));
    xSemaphoreGive(dataMutex);
  }

  spr.fillSprite(COL_BLACK);
  drawRadarGrid();

  Box labels[MAX_TARGETS];
  int numLabels = 0;

  for (int i = 0; i < numTargets; i++) {
    const Target& t = targets[i];
    int brightness = 255;
    if (cfg.sweep) {
      float diff = sweepAngle - t.angle;
      if (diff < 0) diff += 2 * PI;
      brightness = 255 - (int)(diff / (2 * PI) * (255 - MIN_FADE));
    }
    int planeColor = whiteShade(brightness);
    int textColor  = greenShade(brightness);

    if (t.hasHeading) {
      float h = t.heading * PI / 180.0;
      spr.fillTriangle(t.x + px(9) * sin(h),        t.y - px(9) * cos(h),
                       t.x + px(6) * sin(h + 2.35), t.y - px(6) * cos(h + 2.35),
                       t.x + px(6) * sin(h - 2.35), t.y - px(6) * cos(h - 2.35), planeColor);
    } else {
      spr.fillCircle(t.x, t.y, px(3), planeColor);
    }

    // Label to the right of the target, otherwise to the left; draw only if there is space.
    // Lines: callsign, route (if known), altitude + speed
    bool hasRoute = t.from[0] && t.to[0];
    int  w = max(spr.textWidth(t.callsign, FONT_SMALL), spr.textWidth(t.details, FONT_SMALL));
    if (hasRoute) w = max(w, (int)(spr.textWidth(t.from, FONT_SMALL) + ROUTE_ARROW_W + spr.textWidth(t.to, FONT_SMALL)));
    int  h = (hasRoute ? 3 : 2) * LINE_H;
    // The label must lie completely inside the round image: move it towards the
    // center at the top and bottom edge, then right, otherwise left of the target
    int   ly = constrain(t.y - h / 2, CY - LABEL_MAX_DY, CY + LABEL_MAX_DY - h);
    float dy = max(CY - ly, ly + h - CY);
    int   hw = (int)sqrtf(BEZEL_R * BEZEL_R - dy * dy) - 3;   // half the image width at this height
    int   lx = t.x + px(11);
    if (lx + w > CX + hw) lx = t.x - px(11) - w;
    lx = constrain(lx, CX - hw, CX + hw - w);
    Box b = { (int16_t)lx, (int16_t)ly, (int16_t)w, (int16_t)h };
    bool free = true;
    for (int j = 0; j < numLabels && free; j++) if (overlaps(b, labels[j])) free = false;
    if (free) {
      labels[numLabels++] = b;
      spr.setTextColor(textColor, COL_BLACK);
      spr.drawString(t.callsign, b.x, b.y, FONT_SMALL);
      int line = b.y + LINE_H;
      if (hasRoute) { drawRoute(b.x, line, t, textColor); line += LINE_H; }
      spr.drawString(t.details, b.x, line, FONT_SMALL);
    }
  }

  if (cfg.sweep) drawSweep();

  // Title + address of the settings page (disappear 15 s after the first request)
  if (!firstFetchDone || millis() - firstFetchTime < 15000) {
    spr.setTextColor(COL_GREEN, COL_BLACK);
    spr.drawCentreString("Desk Radar", CX, px(38), FONT_TEXT);
    spr.drawCentreString("by GeGeLv", CX, px(64), FONT_SMALL);
    spr.setTextColor(COL_DIM, COL_BLACK);
    spr.drawCentreString(String(MDNS_NAME) + ".local", CX, px(240), FONT_SMALL);
    spr.drawCentreString(WiFi.localIP().toString(), CX, px(256), FONT_SMALL);
  }

  // Status line for errors/limits
  if (statusText[0]) {
    spr.setTextColor(COL_ORANGE, COL_BLACK);
    spr.drawCentreString(statusText, CX, px(294), FONT_SMALL);
  }

  pushRadar();
}

// ---------------------------------------------------------------------------
// Setup & Loop
// ---------------------------------------------------------------------------
bool connectWifi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("DeskRadar");
  WiFi.setAutoReconnect(true);

  for (int attempt = 1; attempt <= 3; attempt++) {
    if (attempt == 1) updateStatusScreen("CONNECTING...", cfg.ssid, TFT_GREEN);
    else              updateStatusScreen("RETRYING", String(attempt) + "/3", TFT_GREEN);

    WiFi.disconnect();
    delay(500);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
    applyTxPower();
    for (int i = 0; i < 24 && WiFi.status() != WL_CONNECTED; i++) delay(500);
    if (WiFi.status() == WL_CONNECTED) return true;
    // 1 = network not found, 4 = connection failed (often a wrong password), 6 = disconnected
    Serial.printf("Wi-Fi attempt %d failed, status %d\n", attempt, WiFi.status());
  }
  return false;
}

void printDisplaySetup() {
  Serial.printf("Display %s, %dx%d, SPI %lu MHz\n", DISPLAY_NAME, SCREEN_SIZE, SCREEN_SIZE, (unsigned long)(TFT_SPI_HZ / 1000000));
  Serial.printf("Pins: SDA=%d SCL=%d CS=%d DC=%d RST=%d BL=%d\n",
                TFT_PIN_SDA, TFT_PIN_SCL, TFT_PIN_CS, TFT_PIN_DC, TFT_PIN_RST, BACKLIGHT_PIN);
}

void setup() {
  Serial.begin(115200);
  delay(1500);  // ESP32-C3: wait for the USB connection to the serial monitor after a reset
  Serial.println();
  Serial.println("=== DeskRadar starting ===");
  pinMode(SETTINGS_BUTTON_PIN, INPUT_PULLUP);
  if (BACKLIGHT_PIN >= 0) { pinMode(BACKLIGHT_PIN, OUTPUT); digitalWrite(BACKLIGHT_PIN, HIGH); }

  printDisplaySetup();
  Serial.println("Display: init...");
  tft.init();
  Serial.println("Display: init ok, color test red/green/blue");
  tft.setRotation(DISPLAY_ROTATION);
  // Short color test: shows right away whether display and wiring work
  tft.fillScreen(TFT_RED);   delay(300);
  tft.fillScreen(TFT_GREEN); delay(300);
  tft.fillScreen(TFT_BLUE);  delay(300);
  tft.fillScreen(TFT_BLACK);
  if (!createRadarSprite()) Serial.println("ERROR: could not allocate memory for the sprite");
  Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());

  dataMutex = xSemaphoreCreateMutex();

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("SYSTEM BOOT...", CX, px(170), FONT_TEXT);

  loadConfiguration();

  preferences.begin("radar-config", false);
  bool configured  = preferences.getBool("configured", false);
  bool forcePortal = preferences.getBool("force_portal", false);
  if (forcePortal) preferences.putBool("force_portal", false);
  preferences.end();

  Serial.printf("Configured: %s, Wi-Fi: %s\n", configured ? "yes" : "no", cfg.ssid.c_str());

  if (configured && !forcePortal && cfg.ssid.length() > 0 && connectWifi()) {
    Serial.printf("Wi-Fi connected, IP %s\n", WiFi.localIP().toString().c_str());
    startHomeWebServer();
    tft.fillScreen(TFT_BLACK);
#if portNUM_PROCESSORS > 1
    xTaskCreatePinnedToCore(networkTask, "net", 16384, nullptr, 1, nullptr, 0);  // core 0, display on core 1
#else
    xTaskCreate(networkTask, "net", 16384, nullptr, 1, nullptr);  // single-core chip (ESP32-C3)
#endif
  } else {
    if (configured && !forcePortal) updateStatusScreen("WI-FI ERROR", "Starting setup...", TFT_ORANGE);
    delay(1000);
    startPortal();
    Serial.printf("Setup Wi-Fi \"%s\" active, password: %s, http://%s\n",
                  AP_SSID, apPassword.c_str(), WiFi.softAPIP().toString().c_str());
  }
}

void checkSettingsButton() {
  if (digitalRead(SETTINGS_BUTTON_PIN) != LOW) return;
  unsigned long pressTime = millis();
  while (millis() - pressTime < 3000) {
    if (digitalRead(SETTINGS_BUTTON_PIN) == HIGH) return;  // not held long enough
    delay(10);
  }
  updateStatusScreen("SETTINGS", "Restarting...", TFT_GREEN);
  preferences.begin("radar-config", false);
  preferences.putBool("force_portal", true);
  preferences.end();
  delay(1000);
  ESP.restart();
}

void rebootDevice() {
  delay(2000);                            // time for the response to reach the browser
  if (factoryReset) esp_wifi_restore();   // Wi-Fi data that an older program may have left in the driver
  ESP.restart();
}

void loop() {
  checkSettingsButton();

  if (portalMode) {
    dnsServer.processNextRequest();
    server.handleClient();
    if (needsReboot) rebootDevice();
    delay(2);
    return;
  }

  if (millis() - lastDrawTime >= FRAME_MS) {
    // Rotate by time instead of per frame so the sweep moves evenly
    unsigned long elapsed = min(millis() - lastDrawTime, 250UL);
    lastDrawTime = millis();
    if (cfg.sweep) {
      sweepAngle += SWEEP_SPEED * elapsed / 1000.0;
      if (sweepAngle >= 2 * PI) sweepAngle -= 2 * PI;
    }
    renderRadarFrame();
  }

  // Settings page on the home Wi-Fi
  server.handleClient();
  pollNetworkScan();
  if (needsReboot) rebootDevice();

  delay(1);  // give the network task some CPU time (important on the single-core ESP32-C3)
}