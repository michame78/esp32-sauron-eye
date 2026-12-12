#pragma once

#include <Arduino.h>

// Default UART pins for HLK-LD2410B (24 GHz mmWave presence & distance radar, 256000 baud, 3.3V UART logic, 5V VCC!)
#ifndef PIN_LD2410_RX
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_LD2410_RX 4
  #else
    #define PIN_LD2410_RX 20
  #endif
#endif

#ifndef PIN_LD2410_TX
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define PIN_LD2410_TX 5
  #else
    #define PIN_LD2410_TX 21
  #endif
#endif

struct LD2410State {
    bool     connected      = false; // True once valid binary frames arrive from HLK-LD2410B
    bool     present        = false; // Any moving or stationary human target detected
    bool     moving         = false;
    bool     stationary     = false;
    uint16_t moveDistCm     = 0;
    uint8_t  moveEnergy     = 0;     // 0..100
    uint16_t statDistCm     = 0;
    uint8_t  statEnergy     = 0;     // 0..100
    uint16_t detectDistCm   = 0;     // Combined distance in cm
    uint32_t lastFrameMs    = 0;
    uint32_t lastPresenceMs = 0;
    uint32_t frameCount     = 0;
};

class LD2410Client {
public:
    void begin(int rxPin = PIN_LD2410_RX, int txPin = PIN_LD2410_TX);
    // Non-blocking UART byte pump (< 30 us per call, safe inside 30-45+ FPS render loop!)
    void poll();
    const LD2410State& state() const { return _st; }

private:
    LD2410State _st;
    uint8_t     _buf[64];
    size_t      _len = 0;
    bool        _started = false;

    void parseBuffer();
};
