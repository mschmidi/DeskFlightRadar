/*
   DeskRadar - Tisch-Flugradar (ESP32 + rundes Display 2,1" GC9B72 oder 1,28" GC9A01)

   Basiert auf "code V8" von arvis91 / GeGeLv
   (https://github.com/arvis91/deskradar), ueberarbeitet:

     - Abrufintervall wird aus dem OpenSky-Tageskontingent berechnet
       (Original lief nach ~12 h ins Limit), HTTP 429 wertet den Header
       X-Rate-Limit-Retry-After-Seconds aus.
     - Setup-WLAN mit zufaelligem Passwort (als WLAN-QR-Code auf dem Display,
       mit der Handy-Kamera scannen),
       Captive-Portal (Seite oeffnet sich automatisch), gespeicherte
       Passwoerter/Secrets werden nie mehr ins HTML geschrieben,
       WLAN-Namen werden HTML-escaped.
     - Moderne Einrichtungsseite (setup_page.h), OpenSky-Zugangsdaten
       per credentials.json-Datei. Im Heim-WLAN jederzeit erreichbar unter
       http://deskradar.local (oder der IP-Adresse).
     - Flugroute (z. B. ZRH -> LHR) unter dem Rufzeichen, von adsbdb.com.
     - API-Antwort wird gestreamt und gefiltert geparst, Parse-Fehler
       werden erkannt.
     - Netzwerk laeuft in einem eigenen FreeRTOS-Task auf Core 0, die
       Animation ruckelt beim Abruf nicht mehr.
     - Es werden die 30 NAECHSTEN Flugzeuge angezeigt, Flugzeuge am Boden
       koennen ausgeblendet werden, geo_altitude als Hoehen-Fallback,
       fehlendes Rufzeichen -> ICAO24-Adresse.
     - Entfernungsringe passen zur Darstellung und sind beschriftet,
       Beschriftungen ueberlappen sich nicht mehr.
     - Kein millis()-Ueberlauf-Problem beim Token mehr (49 Tage).
     - Fehler/Limits werden auf dem Display angezeigt.

   Gespeicherte Einstellungen (Preferences "radar-config") sind kompatibel
   zur Original-V8; ein bereits eingerichtetes Geraet behaelt seine Daten.

   Laeuft auf ESP32-WROOM/ESP32U und ESP32-C3 (z. B. "ESP32-C3 Super Mini").

   Benoetigt: ESP32 Arduino Core, ArduinoJson >= 7, LovyanGFX >= 1.2.28
   (Display-Auswahl, Pins und Einstellungen siehe display.h).
*/
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <math.h>
#include <qrcode.h>   // QR-Code-Generator aus dem ESP32-Core (keine Zusatz-Library noetig)
#include "display.h"     // Display-Treiber und Pins (eigener Tab)
#include "setup_page.h"  // Einrichtungsseite (eigener Tab)

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------
// Die Display-Pins und der Backlight-Pin stehen in display.h.
// BOOT-Taster: 3 s halten = Einstellungsmodus
#if CONFIG_IDF_TARGET_ESP32C3
const int SETTINGS_BUTTON_PIN = 9;   // ESP32-C3 Super Mini
#else
const int SETTINGS_BUTTON_PIN = 0;   // ESP32-WROOM / ESP32U DevKit
#endif

// ---------------------------------------------------------------------------
// Sicherheit
// ---------------------------------------------------------------------------
// Das Setup-WLAN ist mit einem Zufallspasswort geschuetzt, das nur auf dem
// Display steht. Eine zusaetzliche PIN ist daher optional ("" = keine PIN).
const char* DEVICE_PIN = "";
const char* AP_SSID    = "DeskRadar-Setup";
const char* MDNS_NAME  = "deskradar";   // Einstellungen im Heim-WLAN: http://deskradar.local

// Root-Zertifikat (PEM) fuer opensky-network.org. Bei nullptr wird das
// Zertifikat - wie im Original - NICHT geprueft. Wer die Verbindung absichern
// will, traegt hier die Root-CA der OpenSky-Server ein (im Browser ansehbar).
const char* OPENSKY_ROOT_CA = nullptr;

// ---------------------------------------------------------------------------
// OpenSky-Kontingent (siehe https://openskynetwork.github.io/opensky-api/rest.html)
// ---------------------------------------------------------------------------
const long  CREDITS_PER_DAY_AUTH  = 4000;  // angemeldeter Benutzer
const long  CREDITS_PER_DAY_GUEST = 400;   // anonym
const float BUDGET_SAFETY         = 1.10;  // 10 % Reserve
const unsigned long MIN_POLL_MS   = 10000; // OpenSky liefert max. alle 5-10 s neue Daten
const float MIN_RANGE_KM          = 5.0;
const float MAX_RANGE_KM          = 250.0; // groessere Gebiete = mehr RAM + mehr Credits

// ---------------------------------------------------------------------------
// Anzeige
// ---------------------------------------------------------------------------
const int   CX = SCREEN_SIZE / 2, CY = SCREEN_SIZE / 2;   // Radarmitte
const int   PLOT_R  = SCREEN_SIZE * 11 / 24;   // Radius, der der eingestellten Reichweite entspricht
const int   BEZEL_R = CX - (SCREEN_SIZE > 240 ? 3 : 2);   // Aeusserer Rand
const int   MAX_TARGETS = 30;
const float SWEEP_SPEED = 1.25;   // Drehgeschwindigkeit des Radarstrahls (rad / s, ca. 5 s pro Runde)
const float SWEEP_TRAIL = 1.08;   // Laenge des Nachleuchtens (rad)
const int   MIN_FADE    = 50;     // Minimale Helligkeit der Ziele bei aktivem Strahl

#if DISPLAY_TYPE == DISPLAY_GC9B72
const unsigned long FRAME_MS = 66;                          // ~15 FPS (ein Vollbild braucht ueber SPI allein ca. 40 ms)
const lgfx::IFont* const FONT_SMALL = &fonts::DejaVu12;     // Radar-Beschriftung
const lgfx::IFont* const FONT_TEXT  = &fonts::DejaVu18;     // Statusseiten
const int LINE_H        = 13;                               // Zeilenhoehe von FONT_SMALL
const int TEXT_MID      = 6;                                // Mitte der Buchstaben ab Oberkante
const int ROUTE_ARROW_W = 11;                               // Breite des Routen-Pfeils inkl. Abstand
#else
const unsigned long FRAME_MS = 40;                          // ~25 FPS
const lgfx::IFont* const FONT_SMALL = &fonts::Font0;
const lgfx::IFont* const FONT_TEXT  = &fonts::Font2;
const int LINE_H        = 10;
const int TEXT_MID      = 3;
const int ROUTE_ARROW_W = 9;
#endif
const int LABEL_MAX_DY = px(150);                           // Labels hoechstens so weit ueber/unter der Mitte

// Das Radarbild (Sprite) hat 16 feste Farben mit 4 Bit pro Pixel: beim 2,1"-Display
// 65 KB statt 130 KB bei 8 Bit. Mehr RAM bleibt auf dem ESP32-C3 neben WLAN und TLS nicht frei.
// In das Sprite wird mit diesen Farbnummern gezeichnet, nicht mit TFT_...-Farben.
const int COL_BLACK  = 0;
const int COL_GREEN1 = 1;                 // 1..9 = Gruen, dunkel bis hell
const int COL_GREEN  = 9;
const int COL_GRID   = 3;                 // Ringe und Achsen
const int COL_DIM    = 5;                 // dezenter Text
const int COL_WHITE1 = 10;                // 10..14 = Grau bis Weiss (Flugzeuge)
const int COL_WHITE  = 14;
const int COL_ORANGE = 15;

// ---------------------------------------------------------------------------
// Flugrouten (Start -> Ziel) von adsbdb.com, z. B. "ZRH -> LHR" unter dem Rufzeichen.
// OpenSky kennt das Ziel laufender Fluege nicht; adsbdb liefert die geplante
// Route zum Rufzeichen (gut fuer Linienfluege, nicht fuer Privat-/Militaerfluege).
// ---------------------------------------------------------------------------
const int           ROUTE_CACHE_SIZE    = 64;
const unsigned long ROUTE_LOOKUP_GAP_MS = 1500;                    // hoechstens 1 Abfrage / 1.5 s
const unsigned long ROUTE_TTL_MS        = 6UL * 3600UL * 1000UL;   // Route 6 h merken
const unsigned long ROUTE_RETRY_MS      = 5UL * 60UL * 1000UL;     // nach Verbindungsfehler

// ---------------------------------------------------------------------------
// Datentypen & globaler Zustand
// ---------------------------------------------------------------------------
struct Target {
  int16_t x, y;
  float   angle;       // Winkel von der Radarmitte aus (fuer das Ausblenden)
  float   heading;     // Flugrichtung (fuer das Dreieck)
  bool    hasHeading;
  char    callsign[9];
  char    details[20];
  char    from[5];     // Route (IATA-Code, z. B. "ZRH"); leer = unbekannt
  char    to[5];
};

// Zwischenspeicher fuer Flugrouten (nur im Netzwerk-Task benutzt)
enum RouteState : uint8_t { ROUTE_EMPTY, ROUTE_OK, ROUTE_NONE, ROUTE_ERROR };
struct RouteEntry {
  char          callsign[9];
  char          from[5], to[5];
  RouteState    state;
  unsigned long fetchedAt;
};

// Rechteck fuer die Label-Kollisionspruefung. Muss hier oben stehen, weil die
// Arduino IDE Funktionsprototypen (z. B. fuer overlaps()) an den Dateianfang setzt.
struct Box { int16_t x, y, w, h; };

struct Config {
  float  lat, lon, rangeKm;
  bool   sweep, metric, hideGround;
  String ssid, pass;
  String clientId, clientSecret;   // leer = anonymer Zugang
} cfg;

RadarDisplay tft;
LGFX_Sprite  spr(&tft);
Preferences preferences;
WebServer   server(80);
DNSServer   dnsServer;

bool   portalMode  = false;
bool   needsReboot = false;
String wifiNetsJson = "[]";   // gefundene WLANs fuer die Einrichtungsseite
unsigned long lastScanStart = 0;   // Hintergrund-Suche im Heim-WLAN
String apPassword  = "";

// Bounding-Box & Intervall
String lamin, lomin, lamax, lomax;
unsigned long pollIntervalMs = 60000;

// OpenSky-Token (nur im Netzwerk-Task benutzt)
String        accessToken = "";
unsigned long tokenObtainedAt = 0;
unsigned long tokenLifetimeMs = 0;

// Zwischen Netzwerk-Task (Core 0) und Anzeige (Core 1) geteilte Daten
SemaphoreHandle_t dataMutex;
Target sharedTargets[MAX_TARGETS];
int    sharedCount   = 0;
bool   sharedNew     = false;
bool   sharedFetched = false;  // mind. ein erfolgreicher Abruf
char   sharedStatus[48] = "Lade Daten...";

RouteEntry routeCache[ROUTE_CACHE_SIZE];

// Nur von der Anzeige benutzt
Target targets[MAX_TARGETS];
int    numTargets = 0;
char   statusText[48] = "";
bool   firstFetchDone = false;
unsigned long firstFetchTime = 0;
float  sweepAngle = 0.0;
unsigned long lastDrawTime = 0;

// ---------------------------------------------------------------------------
// Hilfsfunktionen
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
// Konfiguration
// ---------------------------------------------------------------------------
void calculateBoundingBox() {
  float dLat = cfg.rangeKm / 111.1;
  float dLon = cfg.rangeKm / (111.1 * cos(cfg.lat * PI / 180.0));
  lamin = String(cfg.lat - dLat, 4);
  lamax = String(cfg.lat + dLat, 4);
  lomin = String(cfg.lon - dLon, 4);
  lomax = String(cfg.lon + dLon, 4);

  // Credits pro Abfrage nach Flaeche der Bounding-Box (Quadratgrad)
  float area = (2 * dLat) * (2 * dLon);
  int credits = area <= 25 ? 1 : area <= 100 ? 2 : area <= 400 ? 3 : 4;
  long budget = cfg.clientId.length() > 0 ? CREDITS_PER_DAY_AUTH : CREDITS_PER_DAY_GUEST;
  pollIntervalMs = (unsigned long)ceil(86400000.0 * credits * BUDGET_SAFETY / budget);
  if (pollIntervalMs < MIN_POLL_MS) pollIntervalMs = MIN_POLL_MS;

  Serial.printf("Bounding-Box %.2f Quadratgrad, %d Credit(s)/Abfrage, Intervall %lu s\n",
                area, credits, pollIntervalMs / 1000);
}

void loadConfiguration() {
  preferences.begin("radar-config", true);
  cfg.lat        = preferences.getFloat("lat", 56.9236);   // Standard: Riga (wie Original)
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
  apPassword = preferences.getString("ap_pass", "");
  preferences.end();

  calculateBoundingBox();
}

// ---------------------------------------------------------------------------
// Setup-Portal
// ---------------------------------------------------------------------------
// ESP32-C3 Super Mini: Die Antenne ist schlecht abgestimmt. Mit voller
// Sendeleistung schlagen WLAN-Verbindungen oft fehl (Handy findet/verbindet das
// Setup-WLAN nicht, Heim-WLAN verbindet nicht). 8.5 dBm reicht auf dem Tisch.
// Muss nach jedem WiFi.mode() gesetzt werden.
void applyTxPower() {
#if CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
}

// Baut aus dem Ergebnis von WiFi.scanNetworks() die WLAN-Liste fuer die Seite
void buildNetsJson(int n) {
  JsonDocument nets;
  JsonArray list = nets.to<JsonArray>();
  for (int i = 0; i < n; ++i) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    int  rssi = WiFi.RSSI(i);
    bool dup  = false;
    for (JsonObject o : list) {             // Duplikate (Mesh): staerkstes Signal behalten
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
    o["l"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;   // mit Passwort
  }
  WiFi.scanDelete();
  wifiNetsJson = "";
  serializeJson(nets, wifiNetsJson);
}

// Setup-Modus: blockierende Suche vor dem Start des Setup-WLANs
void runNetworkScan() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  applyTxPower();
  WiFi.disconnect();
  delay(100);

  int n = WiFi.scanNetworks();
  Serial.printf("Portal: %d WLAN(s) gefunden\n", n);
  buildNetsJson(n);
}

// Heim-WLAN: Suche im Hintergrund starten (Verbindung bleibt bestehen),
// das Ergebnis holt loop() mit pollNetworkScan() ab
void startBackgroundScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  if (lastScanStart != 0 && millis() - lastScanStart < 60000) return;  // max. 1x pro Minute
  lastScanStart = millis();
  WiFi.scanNetworks(true);
}

void pollNetworkScan() {
  int n = WiFi.scanComplete();
  if (n >= 0) buildNetsJson(n);
}

void ensureApPassword() {
  if (apPassword.length() >= 8) return;
  const char* alphabet = "abcdefghjkmnpqrstuvwxyz23456789";  // ohne verwechselbare Zeichen
  apPassword = "";
  for (int i = 0; i < 10; i++) apPassword += alphabet[esp_random() % strlen(alphabet)];
  preferences.begin("radar-config", false);
  preferences.putString("ap_pass", apPassword);
  preferences.end();
}

void handleRoot() {
  // Aktuelle Einstellungen als JSON in die Seite einsetzen (setup_page.h, "__CFG__")
  preferences.begin("radar-config", true);
  bool configured = preferences.getBool("configured", false);
  preferences.end();

  JsonDocument doc;
  doc["ssid"]       = cfg.ssid;
  doc["hasPass"]    = cfg.pass.length() > 0;
  if (configured) { doc["lat"] = cfg.lat; doc["lon"] = cfg.lon; }
  else            { doc["lat"] = nullptr; doc["lon"] = nullptr; }  // neues Geraet: Feld leer lassen
  doc["range"]      = (int)cfg.rangeKm;
  doc["minRange"]   = (int)MIN_RANGE_KM;
  doc["maxRange"]   = (int)MAX_RANGE_KM;
  doc["sweep"]      = cfg.sweep;
  doc["metric"]     = cfg.metric;
  doc["hideGround"] = cfg.hideGround;
  doc["clientId"]   = cfg.clientId;          // das Secret wird nie an die Seite geschickt
  doc["pin"]        = strlen(DEVICE_PIN) > 0;
  doc["nets"]       = serialized(wifiNetsJson);
  doc["mode"]       = portalMode ? "setup" : "home";
  doc["host"]       = String(MDNS_NAME) + ".local";

  if (!portalMode) startBackgroundScan();   // Liste fuer die Seite aktualisieren

  String json;
  serializeJson(doc, json);
  json.replace("<", "\\u003c");             // "</script>" in WLAN-Namen unschaedlich machen

  String page = FPSTR(SETUP_PAGE);
  page.replace("__CFG__", json);
  server.send(200, "text/html; charset=utf-8", page);
}

// WLAN-Liste nachladen (Heim-WLAN: die Hintergrund-Suche dauert ein paar Sekunden)
void handleNets() {
  bool scanning = WiFi.scanComplete() == WIFI_SCAN_RUNNING;
  server.send(200, "application/json", "{\"scanning\":" + String(scanning ? "true" : "false") +
                                       ",\"nets\":" + wifiNetsJson + "}");
}

// Die Seite speichert per fetch() und zeigt die Antwort selbst an
void sendError(const String& msg) {
  server.send(400, "text/plain; charset=utf-8", msg);
}

void handleSave() {
  // Eine fremde Webseite koennte sonst per Formular Einstellungen aendern.
  // Den Header kann nur unsere eigene Seite setzen (Browser blockieren ihn fremd).
  if (server.header("X-DeskRadar") != "1") { sendError("Ungültige Anfrage"); return; }
  if (strlen(DEVICE_PIN) > 0 && server.arg("pin") != DEVICE_PIN) { sendError("Falsche PIN"); return; }

  float lat   = server.arg("lat").toFloat();
  float lon   = server.arg("lon").toFloat();
  float range = server.arg("range").toFloat();
  if (lat < -90 || lat > 90 || lon < -180 || lon > 180) { sendError("Ungültige Koordinaten"); return; }
  if (range < MIN_RANGE_KM || range > MAX_RANGE_KM)     { sendError("Ungültige Reichweite"); return; }

  // WLAN: leeres Feld = gespeicherte Werte behalten
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.length() == 0 && cfg.ssid.length() == 0) { sendError("Bitte ein WLAN auswählen"); return; }
  if (ssid.length() > 0 && pass.length() == 0 && ssid == cfg.ssid) pass = cfg.pass;

  // OpenSky: Client-ID normalisieren, leeres Secret = gespeichertes behalten
  String oid = server.arg("oid");
  String sec = server.arg("osec");
  oid.trim(); sec.trim();
  // Client-IDs heissen "<Login>-api-client" - der Login darf eine E-Mail-Adresse sein
  if (oid.length() > 0 && !oid.endsWith("-api-client")) oid += "-api-client";
  if (oid.length() > 0 && sec.length() == 0) {
    if (oid == cfg.clientId && cfg.clientSecret.length() > 0) sec = cfg.clientSecret;
    else { sendError("Das OpenSky-Client-Secret fehlt"); return; }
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
  if (!portalMode) { server.send(404, "text/plain", "Nicht gefunden"); return; }
  // Captive-Portal: jede fremde URL (z. B. /generate_204) auf die Setup-Seite umleiten
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

void startWebServer() {
  const char* headerKeys[] = { "X-DeskRadar" };
  server.collectHeaders(headerKeys, 1);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/nets", HTTP_GET, handleNets);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();
}

// Heim-WLAN: Einstellungsseite unter http://deskradar.local (und unter der IP)
void startHomeWebServer() {
  // Hinweis: Kein IPv6 einschalten - der Webserver des ESP32-Core 2.0.x hoert nur
  // auf IPv4, Geraete die "deskradar.local" per IPv6 aufloesen erreichen ihn dann nicht.
  if (MDNS.begin(MDNS_NAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("Einstellungen: http://%s.local  oder  http://%s\n", MDNS_NAME, WiFi.localIP().toString().c_str());
  } else {
    Serial.println("mDNS konnte nicht gestartet werden");
  }
  startWebServer();
  // Keine WLAN-Suche beim Start: sie stoert die erste OpenSky-Abfrage.
  // Gesucht wird erst, wenn jemand die Einstellungsseite oeffnet.
}

// --- WLAN-QR-Code ----------------------------------------------------------
// Standardformat "WIFI:T:WPA;S:<Name>;P:<Passwort>;;" - wird von der Kamera-App
// von iPhone und Android erkannt ("Mit WLAN verbinden"). Danach oeffnet sich
// die Einstellungsseite automatisch (Captive-Portal).
const int QR_CY     = px(177);   // Mitte des QR-Codes
const int QR_MAX_PX = px(210);   // max. Kantenlaenge inkl. weissem Rand (passt ins runde Display)
const int QR_QUIET  = 2;     // weisser Rand in Modulen

String wifiQrEscape(const String& in) {
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') out += '\\';
    out += c;
  }
  return out;
}

// Wird von esp_qrcode_generate() aufgerufen, solange der Code im Speicher liegt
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
  qrCfg.qrcode_ecc_level   = ESP_QRCODE_ECC_MED;   // etwas robuster beim Abfotografieren
  if (esp_qrcode_generate(&qrCfg, payload.c_str()) != ESP_OK) return false;

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("EINSTELLUNGEN", CX, px(48), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("Mit Handy-Kamera scannen", CX, px(288), FONT_SMALL);
  tft.drawCentreString(WiFi.softAPIP().toString(), CX, px(306), FONT_SMALL);
  return true;
}

// Fallback: WLAN-Name und Passwort als Text (wie bisher)
void drawWifiTextScreen() {
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("EINSTELLUNGEN", CX, px(82), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("WLAN:", CX, px(124), FONT_TEXT);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString(AP_SSID, CX, px(148), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString("Passwort:", CX, px(186), FONT_TEXT);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString(apPassword, CX, px(210), FONT_TEXT);
  tft.setTextColor(tft.color565(0, 150, 0), TFT_BLACK);
  tft.drawCentreString(WiFi.softAPIP().toString(), CX, px(254), FONT_TEXT);
}

void startPortal() {
  portalMode = true;
  updateStatusScreen("WLAN-SUCHE...", "", TFT_GREEN);
  Serial.println("Portal: suche WLANs...");
  runNetworkScan();
  Serial.println("Portal: Suche fertig");
  ensureApPassword();

  WiFi.mode(WIFI_AP);
  bool apOk = WiFi.softAP(AP_SSID, apPassword.c_str());
  applyTxPower();
  Serial.printf("Portal: softAP %s\n", apOk ? "ok" : "FEHLGESCHLAGEN");
  delay(100);
  dnsServer.start(53, "*", WiFi.softAPIP());

  startWebServer();

  tft.fillScreen(TFT_BLACK);
  if (!drawWifiQrScreen()) drawWifiTextScreen();  // Text nur, falls der QR-Code nicht klappt
}

// ---------------------------------------------------------------------------
// OpenSky (laeuft im Netzwerk-Task)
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
    Serial.printf("Token-Fehler: HTTP %d\n", code);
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

    // Nur die MAX_TARGETS naechsten behalten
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

  // Nach Entfernung sortieren (naechste zuerst -> bekommen bevorzugt ein Label)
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

// Rueckgabe: HTTP-Code, -100 = JSON-Fehler, <0 sonst = Verbindungsfehler
int fetchAndMapFlights(long& retryAfterSec) {
  retryAfterSec = 0;
  WiFiClientSecure client;
  setupTls(client);
  HTTPClient http;
  http.useHTTP10(true);  // kein Chunked-Encoding -> Stream direkt parsebar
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
    filter["states"][0] = true;  // nur die Zustandsvektoren behalten
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    if (err) {
      Serial.printf("JSON-Fehler: %s\n", err.c_str());
      code = -100;
    } else {
      processStates(doc["states"].as<JsonArray>());  // "states": null -> leeres Array
      String remaining = http.header("X-Rate-Limit-Remaining");
      if (remaining.length() > 0) Serial.printf("Verbleibende Credits: %s\n", remaining.c_str());
    }
  } else if (code == 429) {
    retryAfterSec = http.header("X-Rate-Limit-Retry-After-Seconds").toInt();
  }
  http.end();
  return code;
}

// Fuehrt einen Abrufzyklus aus und liefert die Wartezeit bis zum naechsten in ms
unsigned long fetchCycle() {
  static unsigned long errorBackoff = 15000;
  char msg[48];

  if (cfg.clientId.length() > 0 && !tokenValid()) {
    setStatus("Anmeldung...");
    if (!refreshOpenSkyToken()) {
      setStatus("OpenSky-Login fehlgeschlagen");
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
    accessToken = "";  // Token beim naechsten Versuch neu holen
    setStatus("OpenSky: nicht autorisiert");
    unsigned long wait = errorBackoff;
    errorBackoff = min(errorBackoff * 2, 300000UL);
    return wait;
  }
  if (code == 429) {
    unsigned long waitMs = retryAfter > 0 ? (unsigned long)retryAfter * 1000UL : 15UL * 60UL * 1000UL;
    unsigned long mins = (waitMs + 59999UL) / 60000UL;
    if (mins >= 120) snprintf(msg, sizeof(msg), "Limit erreicht - %luh Pause", (mins + 59) / 60);
    else             snprintf(msg, sizeof(msg), "Limit erreicht - %lu min Pause", mins);
    setStatus(msg);
    return waitMs;
  }

  if (code == -100) snprintf(msg, sizeof(msg), "Antwort zu gross/fehlerhaft");
  else if (code < 0) snprintf(msg, sizeof(msg), "Keine Verbindung (%d)", code);
  else               snprintf(msg, sizeof(msg), "API-Fehler %d", code);
  setStatus(msg);
  unsigned long wait = errorBackoff;
  errorBackoff = min(errorBackoff * 2, 300000UL);  // max. 5 min
  return wait;
}

// --- Flugrouten -------------------------------------------------------------
// Nur Rufzeichen von Fluggesellschaften: 3 Buchstaben (ICAO-Code) + Flugnummer,
// z. B. SWR123, EZY12AB. Kennzeichen (HBXYZ) oder ICAO24-Adressen kennt adsbdb nicht.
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

// Freien Platz oder den aeltesten Eintrag verwenden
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

// IATA-Code (ZRH) bevorzugt, sonst ICAO-Code (LSZH)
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
    e->state = ROUTE_NONE;   // Rufzeichen unbekannt
  }
  http.end();
}

// Fragt hoechstens eine fehlende Route ab - die naechsten Flugzeuge zuerst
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
      setStatus("WLAN getrennt...");
      if (millis() - lastReconnect > 15000) {
        lastReconnect = millis();
        WiFi.disconnect();
        WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
        applyTxPower();
      }
      vTaskDelay(pdMS_TO_TICKS(500));
      first = true;  // nach dem Reconnect sofort abrufen
      continue;
    }

    if (first || millis() - lastAttempt >= waitMs) {
      first = false;
      waitMs = fetchCycle();
      lastAttempt = millis();
    } else if (millis() - lastRouteLookup >= ROUTE_LOOKUP_GAP_MS) {
      lastRouteLookup = millis();
      lookupNextRoute();   // Wartezeit zwischen den OpenSky-Abrufen nutzen
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

// ---------------------------------------------------------------------------
// Darstellung (laeuft in loop() auf Core 1)
// ---------------------------------------------------------------------------
// Helligkeit (0-255) -> Farbnummer im Sprite
int greenShade(int b) { return constrain((b * 9 + 127) / 255, 0, 9); }   // 0 = Schwarz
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

// Uebertraegt nur den sichtbaren Kreis (spart rund 20 % der SPI-Zeit)
void pushRadar() {
  const int STRIP = 12;
  const int R = SCREEN_SIZE / 2;
  tft.startWrite();
  for (int y = 0; y < SCREEN_SIZE; y += STRIP) {
    int dy   = y + STRIP <= R ? R - (y + STRIP) : max(0, y - R);   // Zeile, die der Mitte am naechsten ist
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
  if (SCREEN_SIZE > 240) spr.drawCircle(CX, CY, BEZEL_R - 1, COL_GREEN);   // gleiche Strichbreite in mm
  spr.drawLine(CX, CY - BEZEL_R + 2, CX, CY + BEZEL_R - 2, COL_GRID);
  spr.drawLine(CX - BEZEL_R + 2, CY, CX + BEZEL_R - 2, CY, COL_GRID);
  spr.drawRect(CX - px(3), CY - px(3), px(6), px(6), COL_GREEN);

  spr.setTextColor(COL_DIM, COL_BLACK);
  spr.drawCentreString("N", CX, px(5), FONT_SMALL);
  spr.drawCentreString("S", CX, px(343), FONT_SMALL);
  spr.drawString("W", px(6), CY - px(6), FONT_SMALL);
  spr.drawString("E", px(348), CY - px(6), FONT_SMALL);

  // Ringbeschriftung (Richtung Suedost)
  spr.setTextColor(COL_DIM, COL_BLACK);
  for (int i = 1; i <= 3; i++) {
    float km = cfg.rangeKm * i / 3.0;
    float v  = cfg.metric ? km : km / 1.852;
    int   r  = PLOT_R * i / 3;
    String s = String((int)lroundf(v));
    if (i == 3) {   // aeusserster Ring: Beschriftung innen, damit sie nicht abgeschnitten wird
      s += cfg.metric ? "km" : "nm";
      spr.drawString(s, CX + (int)(r * 0.707) - px(4) - spr.textWidth(s, FONT_SMALL), CY + (int)(r * 0.707) - px(8), FONT_SMALL);
    } else {
      spr.drawString(s, CX + (int)(r * 0.707) + px(3), CY + (int)(r * 0.707) - px(3), FONT_SMALL);
    }
  }
}

// "ZRH -> LHR" mit gezeichnetem Pfeil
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

// Radarstrahl mit Nachleuchten: schmale Dreiecke, hinten dunkel, vorne hell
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
  // Neue Daten vom Netzwerk-Task uebernehmen (nicht blockierend)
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

    // Label rechts, sonst links vom Ziel; nur zeichnen wenn frei.
    // Zeilen: Rufzeichen, Route (falls bekannt), Hoehe + Geschwindigkeit
    bool hasRoute = t.from[0] && t.to[0];
    int  w = max(spr.textWidth(t.callsign, FONT_SMALL), spr.textWidth(t.details, FONT_SMALL));
    if (hasRoute) w = max(w, (int)(spr.textWidth(t.from, FONT_SMALL) + ROUTE_ARROW_W + spr.textWidth(t.to, FONT_SMALL)));
    int  h = (hasRoute ? 3 : 2) * LINE_H;
    // Das Label muss ganz im runden Bild liegen: am oberen und unteren Rand zur
    // Mitte ruecken, dann rechts, sonst links vom Ziel
    int   ly = constrain(t.y - h / 2, CY - LABEL_MAX_DY, CY + LABEL_MAX_DY - h);
    float dy = max(CY - ly, ly + h - CY);
    int   hw = (int)sqrtf(BEZEL_R * BEZEL_R - dy * dy) - 3;   // halbe Bildbreite auf dieser Hoehe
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

  // Titel + Adresse der Einstellungsseite (verschwinden 15 s nach dem ersten Abruf)
  if (!firstFetchDone || millis() - firstFetchTime < 15000) {
    spr.setTextColor(COL_GREEN, COL_BLACK);
    spr.drawCentreString("Desk Radar", CX, px(38), FONT_TEXT);
    spr.drawCentreString("by GeGeLv", CX, px(64), FONT_SMALL);
    spr.setTextColor(COL_DIM, COL_BLACK);
    spr.drawCentreString(String(MDNS_NAME) + ".local", CX, px(240), FONT_SMALL);
    spr.drawCentreString(WiFi.localIP().toString(), CX, px(256), FONT_SMALL);
  }

  // Statuszeile bei Fehlern/Limits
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
    if (attempt == 1) updateStatusScreen("VERBINDE...", cfg.ssid, TFT_GREEN);
    else              updateStatusScreen("NEUER VERSUCH", String(attempt) + "/3", TFT_GREEN);

    WiFi.disconnect();
    delay(500);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
    applyTxPower();
    for (int i = 0; i < 24 && WiFi.status() != WL_CONNECTED; i++) delay(500);
    if (WiFi.status() == WL_CONNECTED) return true;
    // 1 = WLAN nicht gefunden, 4 = Verbindung fehlgeschlagen (oft falsches Passwort), 6 = getrennt
    Serial.printf("WLAN-Versuch %d fehlgeschlagen, Status %d\n", attempt, WiFi.status());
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
  delay(1500);  // ESP32-C3: USB-Verbindung zum seriellen Monitor nach dem Reset abwarten
  Serial.println();
  Serial.println("=== DeskRadar startet ===");
  pinMode(SETTINGS_BUTTON_PIN, INPUT_PULLUP);
  if (BACKLIGHT_PIN >= 0) { pinMode(BACKLIGHT_PIN, OUTPUT); digitalWrite(BACKLIGHT_PIN, HIGH); }

  printDisplaySetup();
  Serial.println("Display: init...");
  tft.init();
  Serial.println("Display: init ok, Farbtest rot/gruen/blau");
  tft.setRotation(DISPLAY_ROTATION);
  // Kurzer Farbtest: zeigt sofort, ob Display und Verdrahtung funktionieren
  tft.fillScreen(TFT_RED);   delay(300);
  tft.fillScreen(TFT_GREEN); delay(300);
  tft.fillScreen(TFT_BLUE);  delay(300);
  tft.fillScreen(TFT_BLACK);
  if (!createRadarSprite()) Serial.println("FEHLER: Sprite-Speicher konnte nicht reserviert werden");
  Serial.printf("Freier Heap: %u Bytes\n", ESP.getFreeHeap());

  dataMutex = xSemaphoreCreateMutex();

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString("SYSTEM BOOT...", CX, px(170), FONT_TEXT);

  loadConfiguration();

  preferences.begin("radar-config", false);
  bool configured  = preferences.getBool("configured", false);
  bool forcePortal = preferences.getBool("force_portal", false);
  if (forcePortal) preferences.putBool("force_portal", false);
  preferences.end();

  Serial.printf("Konfiguriert: %s, WLAN: %s\n", configured ? "ja" : "nein", cfg.ssid.c_str());

  if (configured && !forcePortal && cfg.ssid.length() > 0 && connectWifi()) {
    Serial.printf("WLAN verbunden, IP %s\n", WiFi.localIP().toString().c_str());
    startHomeWebServer();
    tft.fillScreen(TFT_BLACK);
#if portNUM_PROCESSORS > 1
    xTaskCreatePinnedToCore(networkTask, "net", 16384, nullptr, 1, nullptr, 0);  // Core 0, Anzeige auf Core 1
#else
    xTaskCreate(networkTask, "net", 16384, nullptr, 1, nullptr);  // Einkern-Chip (ESP32-C3)
#endif
  } else {
    if (configured && !forcePortal) updateStatusScreen("WLAN FEHLER", "Starte Setup...", TFT_ORANGE);
    delay(1000);
    startPortal();
    Serial.printf("Setup-WLAN \"%s\" aktiv, Passwort: %s, http://%s\n",
                  AP_SSID, apPassword.c_str(), WiFi.softAPIP().toString().c_str());
  }
}

void checkSettingsButton() {
  if (digitalRead(SETTINGS_BUTTON_PIN) != LOW) return;
  unsigned long pressTime = millis();
  while (millis() - pressTime < 3000) {
    if (digitalRead(SETTINGS_BUTTON_PIN) == HIGH) return;  // zu kurz gedrueckt
    delay(10);
  }
  updateStatusScreen("EINSTELLUNGEN", "Neustart...", TFT_GREEN);
  preferences.begin("radar-config", false);
  preferences.putBool("force_portal", true);
  preferences.end();
  delay(1000);
  ESP.restart();
}

void loop() {
  checkSettingsButton();

  if (portalMode) {
    dnsServer.processNextRequest();
    server.handleClient();
    if (needsReboot) { delay(2000); ESP.restart(); }
    delay(2);
    return;
  }

  if (millis() - lastDrawTime >= FRAME_MS) {
    // Nach Zeit statt pro Bild drehen, damit der Strahl gleichmaessig laeuft
    unsigned long elapsed = min(millis() - lastDrawTime, 250UL);
    lastDrawTime = millis();
    if (cfg.sweep) {
      sweepAngle += SWEEP_SPEED * elapsed / 1000.0;
      if (sweepAngle >= 2 * PI) sweepAngle -= 2 * PI;
    }
    renderRadarFrame();
  }

  // Einstellungsseite im Heim-WLAN
  server.handleClient();
  pollNetworkScan();
  if (needsReboot) { delay(2000); ESP.restart(); }

  delay(1);  // Rechenzeit fuer den Netzwerk-Task freigeben (wichtig auf dem Einkern-ESP32-C3)
}