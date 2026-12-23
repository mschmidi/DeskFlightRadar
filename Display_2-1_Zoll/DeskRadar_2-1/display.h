/*
   DeskRadar - Display-Treiber und Pins
   Runde TFTs mit 4-Draht-SPI (LovyanGFX >= 1.2.28):
     - 2,1"  360x360, Controller GC9B72
     - 1,28" 240x240, Controller GC9A01

   Hier (und nur hier) stehen Verdrahtung und Display-Einstellungen. In der
   Bibliothek selbst muss nichts angepasst werden.
*/
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ---- Welches Display ist angeschlossen? ------------------------------------
// Der Controller steht hinten auf der Display-Platine ("IC: ...").
#define DISPLAY_GC9B72 1   // 2,1"  (gross)
#define DISPLAY_GC9A01 2   // 1,28" (klein)

// Die Auswahl steht in display_groesse.h. In jedem Ordner ist sie schon richtig.
#ifndef DISPLAY_TYPE
#include "display_groesse.h"
#endif

// ---- Pins ------------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32C3
// ESP32-C3 Super Mini. Die Strapping-Pins 2, 8, 9 und die USB-Pins bleiben frei.
const int TFT_PIN_SCL = 4;
const int TFT_PIN_SDA = 6;
const int TFT_PIN_CS  = 7;
const int TFT_PIN_DC  = 10;
const int TFT_PIN_RST = 3;
const int BACKLIGHT_PIN = 5;    // BL (nur 2,1"): muss HIGH sein, sonst bleibt das Bild dunkel. Das 1,28" hat keinen BL-Anschluss.
#define TFT_SPI_HOST SPI2_HOST
#else
// ESP32-WROOM / ESP32U DevKit
const int TFT_PIN_SCL = 18;
const int TFT_PIN_SDA = 23;
const int TFT_PIN_CS  = 15;
const int TFT_PIN_DC  = 2;
const int TFT_PIN_RST = 4;
const int BACKLIGHT_PIN = 21;
#define TFT_SPI_HOST SPI3_HOST
#endif
// SDO und TE am 2,1"-Display bleiben frei.

// ---- Einstellungen ---------------------------------------------------------
#if DISPLAY_TYPE == DISPLAY_GC9B72
typedef lgfx::Panel_GC9B72 RadarPanel;
const char* const DISPLAY_NAME  = "GC9B72 2,1\"";
const int      SCREEN_SIZE      = 360;
const bool     DISPLAY_INVERT   = false;      // umschalten, falls das Bild wie ein Foto-Negativ aussieht
const bool     DISPLAY_RGB      = true;       // umschalten, falls Rot und Blau vertauscht sind
#elif DISPLAY_TYPE == DISPLAY_GC9A01
typedef lgfx::Panel_GC9A01 RadarPanel;
const char* const DISPLAY_NAME  = "GC9A01 1,28\"";
const int      SCREEN_SIZE      = 240;
const bool     DISPLAY_INVERT   = true;       // umschalten, falls das Bild wie ein Foto-Negativ aussieht
const bool     DISPLAY_RGB      = false;      // umschalten, falls Rot und Blau vertauscht sind
#else
#error "DISPLAY_TYPE muss DISPLAY_GC9B72 oder DISPLAY_GC9A01 sein"
#endif
const int      DISPLAY_ROTATION = 0;          // 0 = Stiftleiste unten, 2 = Stiftleiste oben (1/3 = seitlich)
const uint32_t TFT_SPI_HZ       = 40000000;   // bei Bildstoerungen (lange Kabel) auf 20000000 senken

// Alle Layout-Masse im Sketch sind fuer 360 Pixel angegeben; px() rechnet sie auf das
// angeschlossene Display um. (Steht hier und nicht im Sketch, weil die Arduino IDE ihre
// Funktionsprototypen vor die erste Funktion setzt, also noch vor die Datentypen.)
constexpr int px(int v) { return (v * SCREEN_SIZE + 180) / 360; }

// ---- Treiber ---------------------------------------------------------------
class RadarDisplay : public lgfx::LGFX_Device {
  RadarPanel    _panel;
  lgfx::Bus_SPI _bus;

public:
  RadarDisplay() {
    auto bus = _bus.config();
    bus.spi_host    = TFT_SPI_HOST;
    bus.spi_mode    = 0;
    bus.freq_write  = TFT_SPI_HZ;
    bus.pin_sclk    = TFT_PIN_SCL;
    bus.pin_mosi    = TFT_PIN_SDA;
    bus.pin_miso    = -1;               // Display wird nicht ausgelesen
    bus.pin_dc      = TFT_PIN_DC;
    bus.dma_channel = SPI_DMA_CH_AUTO;
    _bus.config(bus);
    _panel.setBus(&_bus);

    auto panel = _panel.config();
    panel.pin_cs     = TFT_PIN_CS;
    panel.pin_rst    = TFT_PIN_RST;
    panel.pin_busy   = -1;
    panel.readable   = false;
    panel.invert     = DISPLAY_INVERT;
    panel.rgb_order  = DISPLAY_RGB;
    panel.bus_shared = false;
    _panel.config(panel);
    setPanel(&_panel);
  }
};
