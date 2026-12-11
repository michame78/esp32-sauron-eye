#pragma once

#include <LovyanGFX.hpp>

// Configurable pin defaults:
// - ESP32-C3 SuperMini default: SCL=4, SDA(MOSI)=3, DC=10, CS=1, RST=0, BL=-1
// - ESP32-S3 SuperMini / Zero / DevKitC default (set in platformio.ini): SCL=12, SDA=11, CS=10, DC=9, RST=14, BL=13
// - Waveshare ESP32-S3-LCD-1.28 all-in-one (set in platformio.ini): SCL=10, SDA=11, CS=9, DC=8, RST=14, BL=2
#ifndef PIN_TFT_SCLK
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_TFT_SCLK 12
  #else
    #define PIN_TFT_SCLK 4
  #endif
#endif

#ifndef PIN_TFT_MOSI
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_TFT_MOSI 11
  #else
    #define PIN_TFT_MOSI 3
  #endif
#endif

#ifndef PIN_TFT_DC
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_TFT_DC 9
  #else
    #define PIN_TFT_DC 10
  #endif
#endif

#ifndef PIN_TFT_CS
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_TFT_CS 10
  #else
    #define PIN_TFT_CS 1
  #endif
#endif

#ifndef PIN_TFT_RST
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_TFT_RST 14
  #else
    #define PIN_TFT_RST 0
  #endif
#endif

#ifndef PIN_TFT_BL
  #define PIN_TFT_BL -1
#endif

#ifndef TFT_SPI_FREQ
  #define TFT_SPI_FREQ 40000000
#endif

class LGFX_C3_Round : public lgfx::LGFX_Device {
    lgfx::Panel_GC9A01 _panel;
    lgfx::Bus_SPI      _bus;
#if (PIN_TFT_BL >= 0)
    lgfx::Light_PWM    _light;
#endif

public:
    LGFX_C3_Round() {
        {
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = TFT_SPI_FREQ;
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = true;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO; // Async SPI DMA for ping-pong double buffering!
            cfg.pin_sclk    = PIN_TFT_SCLK;
            cfg.pin_mosi    = PIN_TFT_MOSI;
            cfg.pin_miso    = -1;
            cfg.pin_dc      = PIN_TFT_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs           = PIN_TFT_CS;
            cfg.pin_rst          = PIN_TFT_RST;
            cfg.pin_busy         = -1;
            cfg.panel_width      = 240;
            cfg.panel_height     = 240;
            cfg.offset_x         = 0;
            cfg.offset_y         = 0;
            cfg.offset_rotation  = 0;
            cfg.dummy_read_pixel = 8;
            cfg.dummy_read_bits  = 1;
            cfg.readable         = false;
            cfg.invert           = true;
            cfg.rgb_order        = false; // GC9A01 requires MAD_BGR (false) for true Red/Orange/Blue!
            cfg.dlen_16bit       = false;
            cfg.bus_shared       = false;
            _panel.config(cfg);
        }
#if (PIN_TFT_BL >= 0)
        {
            auto cfg = _light.config();
            cfg.pin_bl      = PIN_TFT_BL;
            cfg.invert      = false;
            cfg.freq        = 12000;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
#endif
        setPanel(&_panel);
    }
};
