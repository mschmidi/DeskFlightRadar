/*
   DeskRadar - display driver and pins
   Round TFTs with 4-wire SPI (LovyanGFX >= 1.2.28):
     - 2.1"  360x360, controller GC9B72
     - 1.28" 240x240, controller GC9A01

   Wiring and display settings are defined here (and only here). Nothing has to
   be changed in the library itself.
*/
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ---- Which display is connected? -------------------------------------------
// The controller is printed on the back of the display board ("IC: ...").
#define DISPLAY_GC9B72 1   // 2.1"  (large)
#define DISPLAY_GC9A01 2   // 1.28" (small)

// The selection is made in display_size.h. It is already correct in each folder.
#ifndef DISPLAY_TYPE
#include "display_size.h"
#endif

// ---- Pins ------------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32C3
// ESP32-C3 Super Mini. The strapping pins 2, 8, 9 and the USB pins stay free.
const int TFT_PIN_SCL = 4;
const int TFT_PIN_SDA = 6;
const int TFT_PIN_CS  = 7;
const int TFT_PIN_DC  = 10;
const int TFT_PIN_RST = 3;
const int BACKLIGHT_PIN = 5;    // BL (2.1" only): must be HIGH, otherwise the image stays dark. The 1.28" has no BL pin.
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
// SDO and TE on the 2.1" display stay unconnected.

// ---- Settings --------------------------------------------------------------
#if DISPLAY_TYPE == DISPLAY_GC9B72
typedef lgfx::Panel_GC9B72 RadarPanel;
const char* const DISPLAY_NAME  = "GC9B72 2.1\"";
const int      SCREEN_SIZE      = 360;
const bool     DISPLAY_INVERT   = false;      // toggle if the image looks like a photo negative
const bool     DISPLAY_RGB      = true;       // toggle if red and blue are swapped
#elif DISPLAY_TYPE == DISPLAY_GC9A01
typedef lgfx::Panel_GC9A01 RadarPanel;
const char* const DISPLAY_NAME  = "GC9A01 1.28\"";
const int      SCREEN_SIZE      = 240;
const bool     DISPLAY_INVERT   = true;       // toggle if the image looks like a photo negative
const bool     DISPLAY_RGB      = false;      // toggle if red and blue are swapped
#else
#error "DISPLAY_TYPE must be DISPLAY_GC9B72 or DISPLAY_GC9A01"
#endif
const int      DISPLAY_ROTATION = 0;          // 0 = pin header at the bottom, 2 = at the top (1/3 = sideways)
const uint32_t TFT_SPI_HZ       = 40000000;   // lower to 20000000 if the image is disturbed (long wires)

// All layout sizes in the sketch are given for 360 pixels; px() converts them to the
// connected display. (It is here and not in the sketch because the Arduino IDE puts its
// function prototypes before the first function, which means before the data types.)
constexpr int px(int v) { return (v * SCREEN_SIZE + 180) / 360; }

// ---- Driver ----------------------------------------------------------------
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
    bus.pin_miso    = -1;               // the display is not read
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
