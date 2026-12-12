#include "LD2410Client.h"

void LD2410Client::begin(int rxPin, int txPin) {
    if (rxPin < 0 || txPin < 0) return;
    Serial1.setRxBufferSize(1024);
    Serial1.begin(256000, SERIAL_8N1, rxPin, txPin);
    _started = true;
    Serial.printf("[LD2410] UART1 listening @ 256000 baud (RX=GPIO%d, TX=GPIO%d)\n", rxPin, txPin);
}

void LD2410Client::poll() {
    if (!_started) return;

    uint32_t now = millis();
    int budget = 512; // Drain full UART RX buffer cleanly without stalling 30+ FPS rendering
    while (Serial1.available() > 0 && budget-- > 0) {
        uint8_t b = (uint8_t)Serial1.read();
        if (_len < sizeof(_buf)) {
            _buf[_len++] = b;
        } else {
            memmove(_buf, _buf + 1, sizeof(_buf) - 1);
            _buf[sizeof(_buf) - 1] = b;
        }

        // Check for HLK-LD2410 reporting frame footer: F8 F7 F6 F5
        if (_len >= 12 &&
            _buf[_len - 4] == 0xF8 && _buf[_len - 3] == 0xF7 &&
            _buf[_len - 2] == 0xF6 && _buf[_len - 1] == 0xF5) {
            parseBuffer();
            _len = 0;
        }
    }

    // Mark disconnected if no valid frames received for > 6 seconds
    if (_st.connected && (now - _st.lastFrameMs > 6000UL)) {
        _st.connected  = false;
        _st.present    = false;
        _st.moving     = false;
        _st.stationary = false;
    }
}

void LD2410Client::parseBuffer() {
    // Search BACKWARDS from the F8 F7 F6 F5 footer for the nearest F4 F3 F2 F1 header!
    // This makes frame recovery 100% immune to any earlier dropped/noisy UART byte.
    int hdr = -1;
    for (int i = (int)_len - 18; i >= 0; --i) {
        if (_buf[i] == 0xF4 && _buf[i + 1] == 0xF3 &&
            _buf[i + 2] == 0xF2 && _buf[i + 3] == 0xF1) {
            hdr = i;
            break;
        }
    }
    if (hdr < 0) return;

    size_t avail = _len - (size_t)hdr;
    if (avail < 23) return; // Normal target frame is 23 bytes

    // Byte layout after F4 F3 F2 F1:
    // [4..5]  uint16 payloadLen
    // [6]     dataType (0x02 = normal, 0x01 = engineering)
    // [7]     head marker (0xAA)
    // [8]     targetState (0=none, 1=moving, 2=stationary, 3=both)
    // [9..10] movingDistCm (LE)
    // [11]    movingEnergy (0..100)
    // [12..13] statDistCm (LE)
    // [14]    statEnergy (0..100)
    // [15..16] detectDistCm (LE)
    const uint8_t* f = _buf + hdr;
    uint8_t dtype = f[6];
    if ((dtype != 0x02 && dtype != 0x01) || f[7] != 0xAA) return;

    uint8_t tState = f[8];
    uint16_t mDist = (uint16_t)f[9]  | ((uint16_t)f[10] << 8);
    uint8_t  mEng  = f[11];
    uint16_t sDist = (uint16_t)f[12] | ((uint16_t)f[13] << 8);
    uint8_t  sEng  = f[14];
    uint16_t dDist = (uint16_t)f[15] | ((uint16_t)f[16] << 8);

    uint32_t now = millis();
    if (!_st.connected) {
        Serial.println("[LD2410] 24 GHz mmWave Radar DETECTED!");
    }
    _st.connected    = true;
    _st.lastFrameMs  = now;
    _st.frameCount++;
    _st.moving       = (tState == 0x01 || tState == 0x03) && (mEng > 0);
    _st.stationary   = (tState == 0x02 || tState == 0x03) && (sEng > 0);
    _st.present      = (_st.moving || _st.stationary);
    _st.moveDistCm   = mDist;
    _st.moveEnergy   = mEng;
    _st.statDistCm   = sDist;
    _st.statEnergy   = sEng;
    _st.detectDistCm = (dDist > 0) ? dDist : (_st.moving ? mDist : sDist);

    if (_st.present) {
        _st.lastPresenceMs = now;
    }
}
