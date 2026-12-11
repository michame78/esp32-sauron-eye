#pragma once

#include <LovyanGFX.hpp>

// ESP32-C3 + GC9A01 1.28" 240x240 round SPI display
// Verified pinout from original firmware: SCL=GPIO4, SDA(MOSI)=GPIO3, DC=GPIO10, CS=GPIO1, RST=GPIO0
class LGFX_C3_Round : public lgfx::LGFX_Device {
    lgfx::Panel_GC9A01 _panel;
    lgfx::Bus_SPI      _bus;

public:
    LGFX_C3_Round() {
        {
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 40000000;
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = true;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO; // Async SPI DMA for ping-pong double buffering!
            cfg.pin_sclk    = 4;
            cfg.pin_mosi    = 3;
            cfg.pin_miso    = -1;
            cfg.pin_dc      = 10;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs           = 1;
            cfg.pin_rst          = 0;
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
        setPanel(&_panel);
    }
};
