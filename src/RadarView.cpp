#include "RadarView.h"
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <time.h>

// Refined high-contrast RGB565 palette for IPS GC9A01
static constexpr uint16_t COL_BG        = 0x0042; // deep space navy-black
static constexpr uint16_t COL_PANEL     = 0x08C5; // subtle card fill
static constexpr uint16_t COL_GRID      = 0x0A49; // dim radar teal
static constexpr uint16_t COL_GRID_OUT  = 0x1B8F; // outer bezel ring
static constexpr uint16_t COL_SWEEP_HI  = 0x15E8; // bright radar sweep
static constexpr uint16_t COL_SWEEP_MID = 0x0B85; // trailing sweep 1
static constexpr uint16_t COL_SWEEP_LOW = 0x0963; // trailing sweep 2
static constexpr uint16_t COL_RUNWAY    = 0x6B6D; // runway slate
static constexpr uint16_t COL_HOME      = 0x07E0; // home green
static constexpr uint16_t COL_TEXT_DIM  = 0x8C71; // secondary gray-blue
static constexpr uint16_t COL_TEXT_HI   = 0xFFFF; // crisp white
static constexpr uint16_t COL_CYAN      = 0x07FF;
static constexpr uint16_t COL_GREEN     = 0x3F29;
static constexpr uint16_t COL_YELLOW    = 0xFEA0;
static constexpr uint16_t COL_ORANGE    = 0xFD20;
static constexpr uint16_t COL_MAGENTA   = 0xF998;
static constexpr uint16_t COL_RED       = 0xF800;
static constexpr uint16_t COL_BLUE      = 0x3C9F;
static constexpr uint16_t COL_SILVER    = 0xBDF7;

struct RunwayDef {
    const char* icao;
    double lat1, lon1;
    double lat2, lon2;
};

static const RunwayDef RUNWAYS[] = {
    { "LKPD", 50.0124, 15.7243, 50.0144, 15.7590 }, // Pardubice 09/27
    { "LKHK", 50.2530, 15.8330, 50.2535, 15.8620 }, // Hradec Kralove
    { "LKPR", 50.1062, 14.2348, 50.0954, 14.2817 }, // Praha 06/24
    { "LKPR", 50.1157, 14.2485, 50.0913, 14.2742 }, // Praha 12/30
    { "LKTB", 49.1539, 16.6780, 49.1487, 16.7120 }, // Brno 09/27
    { "LKMT", 49.7040, 18.0970, 49.6870, 18.1330 }, // Ostrava 04/22
};

static const char* CZ_DAYS[7] = {
    "NEDELE", "PONDELI", "UTERY", "STREDA", "CTVRTEK", "PATEK", "SOBOTA"
};

static const char* CZ_DAYS_SHORT[7] = {
    "NE", "PO", "UT", "ST", "CT", "PA", "SO"
};

static uint16_t altitudeColor(const Aircraft& ac) {
    if (ac.onGround || ac.altFt < 3000) return COL_GREEN;
    if (ac.altFt < 15000) return COL_CYAN;
    if (ac.altFt < 30000) return COL_YELLOW;
    return COL_MAGENTA;
}

static uint16_t tempColor(float t) {
    if (t < 0.0f)  return COL_BLUE;
    if (t < 10.0f) return COL_CYAN;
    if (t < 22.0f) return COL_GREEN;
    if (t < 28.0f) return COL_YELLOW;
    return COL_ORANGE;
}

bool RadarView::init(LGFX_C3_Round& tft) {
    _tft = &tft;
    _tft->init();
    _tft->setRotation(0);
    _tft->setBrightness(255);
    _tft->fillScreen(COL_BG);

    _strip.setPsram(false);
    _strip.setColorDepth(16);
    _stripOk = _strip.createSprite(SCREEN_W, STRIP_H);

    _stripB.setPsram(false);
    _stripB.setColorDepth(16);
    _stripBOk = _stripB.createSprite(SCREEN_W, STRIP_H);

    if (!_stripOk) {
        Serial.println("ERROR: failed to allocate 240x40 strip sprite!");
    } else {
        _strip.setFont(&fonts::Font0);
        initSauronTables();
        Serial.printf("Strip sprites OK (240x%d, pingPong=%d, free heap %u)\n",
                      STRIP_H, _stripBOk ? 1 : 0, ESP.getFreeHeap());
    }
    return _stripOk;
}

void RadarView::setRotation(uint8_t rot) {
    if (_tft) {
        _tft->setRotation(rot & 3);
    }
}

void RadarView::drawStatusScreen(const char* title, const char* line1, const char* line2,
                                 uint16_t accentColor) {
    if (!_tft) return;
    _tft->startWrite();
    _tft->fillScreen(COL_BG);
    _tft->drawCircle(CX, CY, 115, accentColor);
    _tft->drawCircle(CX, CY, 114, COL_GRID_OUT);
    _tft->setTextDatum(lgfx::middle_center);

    _tft->setFont(&fonts::Font4);
    _tft->setTextSize(1);
    _tft->setTextColor(accentColor, COL_BG);
    _tft->drawString(title, CX, CY - 28);

    _tft->setFont(&fonts::Font2);
    _tft->setTextColor(COL_TEXT_HI, COL_BG);
    _tft->drawString(line1 ? line1 : "", CX, CY + 6);

    _tft->setTextColor(COL_TEXT_DIM, COL_BG);
    _tft->drawString(line2 ? line2 : "", CX, CY + 28);
    _tft->endWrite();
}

void RadarView::applyStripDimming(uint8_t brightnessPct) {
    if (brightnessPct >= 99) return;
    uint16_t* buf = (uint16_t*)_strip.getBuffer();
    if (!buf) return;

    uint32_t scale = ((uint32_t)brightnessPct * 256U) / 100U;
    const size_t total = (size_t)SCREEN_W * STRIP_H;
    for (size_t i = 0; i < total; ++i) {
        uint16_t raw = buf[i];
        if (raw == 0) continue;
        uint16_t c = __builtin_bswap16(raw);
        uint32_t r = (((c >> 11) & 0x1F) * scale) >> 8;
        uint32_t g = (((c >> 5)  & 0x3F) * scale) >> 8;
        uint32_t b = ((c         & 0x1F) * scale) >> 8;
        uint16_t out = (uint16_t)((r << 11) | (g << 5) | b);
        buf[i] = __builtin_bswap16(out);
    }
}

void RadarView::drawWeatherIcon(int16_t x, int16_t y, int16_t r, int wmoCode, bool isDay) {
    auto drawCloud = [&](int16_t cx, int16_t cy, int16_t cr, uint16_t col) {
        _strip.fillCircle(cx - cr / 2, cy + cr / 5, (cr * 3) / 5, col);
        _strip.fillCircle(cx + cr / 2, cy + cr / 4, cr / 2, col);
        _strip.fillCircle(cx, cy - cr / 6, (cr * 3) / 4, col);
        _strip.fillRoundRect(cx - cr, cy + cr / 6, cr * 2, (cr * 3) / 5, cr / 4, col);
    };

    auto drawSun = [&](int16_t sx, int16_t sy, int16_t sr) {
        if (isDay) {
            _strip.fillCircle(sx, sy, (sr * 3) / 5, COL_YELLOW);
            for (int a = 0; a < 360; a += 45) {
                float rad = a * 0.0174532925f;
                int16_t x1 = sx + (int16_t)roundf(cosf(rad) * (sr * 0.78f));
                int16_t y1 = sy + (int16_t)roundf(sinf(rad) * (sr * 0.78f));
                int16_t x2 = sx + (int16_t)roundf(cosf(rad) * sr);
                int16_t y2 = sy + (int16_t)roundf(sinf(rad) * sr);
                _strip.drawLine(x1, y1, x2, y2, COL_ORANGE);
            }
        } else {
            _strip.fillCircle(sx, sy, (sr * 2) / 3, COL_YELLOW);
            _strip.fillCircle(sx + sr / 3, sy - sr / 4, (sr * 3) / 5, COL_BG);
        }
    };

    if (wmoCode <= 1) {
        drawSun(x, y, r);
    } else if (wmoCode == 2) {
        drawSun(x - r / 3, y - r / 3, (r * 3) / 4);
        drawCloud(x + r / 6, y + r / 6, (r * 4) / 5, COL_TEXT_HI);
    } else if (wmoCode == 3) {
        drawCloud(x - r / 5, y - r / 5, (r * 3) / 4, COL_TEXT_DIM);
        drawCloud(x + r / 6, y + r / 6, (r * 4) / 5, COL_SILVER);
    } else if (wmoCode <= 48) {
        drawCloud(x, y - r / 5, (r * 3) / 4, COL_TEXT_DIM);
        _strip.drawFastHLine(x - r, y + r / 2, r * 2, COL_SILVER);
        _strip.drawFastHLine(x - (r * 3) / 4, y + (r * 4) / 5, (r * 3) / 2, COL_TEXT_DIM);
    } else if ((wmoCode >= 51 && wmoCode <= 67) || (wmoCode >= 80 && wmoCode <= 82)) {
        drawCloud(x, y - r / 4, (r * 4) / 5, COL_SILVER);
        for (int i = -1; i <= 1; ++i) {
            int16_t rx = x + i * (r / 2);
            _strip.drawLine(rx, y + r / 3, rx - 3, y + r, COL_CYAN);
        }
    } else if ((wmoCode >= 71 && wmoCode <= 77) || (wmoCode >= 85 && wmoCode <= 86)) {
        drawCloud(x, y - r / 4, (r * 4) / 5, COL_SILVER);
        for (int i = -1; i <= 1; ++i) {
            int16_t sx = x + i * (r / 2);
            int16_t sy = y + (r * 2) / 3;
            _strip.fillCircle(sx, sy, 2, COL_TEXT_HI);
        }
    } else {
        drawCloud(x, y - r / 4, (r * 4) / 5, COL_TEXT_DIM);
        _strip.fillTriangle(x + 2, y + r / 5, x - 5, y + (r * 3) / 5, x + 1, y + (r * 3) / 5, COL_YELLOW);
        _strip.fillTriangle(x - 1, y + (r * 2) / 5, x + 4, y + (r * 2) / 5, x - 3, y + r, COL_ORANGE);
    }
}

void RadarView::drawJetSilhouette(int16_t px, int16_t py, float trackDeg, float scale, uint16_t col) {
    float rad = trackDeg * 0.0174532925f;
    float s = sinf(rad);
    float c = cosf(rad);

    auto rotX = [&](float lx, float ly) -> int16_t {
        return px + (int16_t)roundf((lx * c + ly * s) * scale);
    };
    auto rotY = [&](float lx, float ly) -> int16_t {
        return py + (int16_t)roundf((lx * s - ly * c) * scale);
    };

    // Fuselage (nose at ly=+7, tail at ly=-6)
    _strip.fillTriangle(rotX(0, 7), rotY(0, 7),
                        rotX(-1.6f, -5), rotY(-1.6f, -5),
                        rotX(1.6f, -5), rotY(1.6f, -5), col);
    // Swept main wings
    _strip.fillTriangle(rotX(0, 2.5f), rotY(0, 2.5f),
                        rotX(-6.5f, -2.5f), rotY(-6.5f, -2.5f),
                        rotX(6.5f, -2.5f), rotY(6.5f, -2.5f), col);
    // Tailplane
    _strip.fillTriangle(rotX(0, -3.5f), rotY(0, -3.5f),
                        rotX(-3.2f, -6.2f), rotY(-3.2f, -6.2f),
                        rotX(3.2f, -6.2f), rotY(3.2f, -6.2f), col);
}

static uint32_t s_accCpuUs = 0;
static uint32_t s_accDmaUs = 0;
static volatile bool s_alarmActive = false;
static bool     s_ldConnected    = false;
static bool     s_ldPresent      = false;
static bool     s_ldMoving       = false;
static uint16_t s_ldDistCm       = 0;
static uint8_t  s_ldMoveEnergy   = 0;

void RadarView::renderBlackSleep() {
    if (!_tft) return;
    if (!_blackPainted) {
        _tft->waitDMA();
        _tft->startWrite();
        _tft->fillScreen(0x0000);
        _tft->endWrite();
        _tft->setBrightness(0); // Turns off physical backlight LED when PIN_TFT_BL >= 0 (e.g. ESP32-S3 / Waveshare)
        _blackPainted = true;
    }
}

void RadarView::renderFrame(const RadarConfig& cfg, const AdsbState& adsb,
                            const WeatherState& weather, const struct tm* tmNow,
                            float sweepDeg, bool sleeping) {
    if (!_tft || !_stripOk) return;

    if (sleeping && cfg.sleepStyle == 0) {
        renderBlackSleep();
        return;
    }
    if (_blackPainted) {
        _tft->setBrightness(255);
        _blackPainted = false;
    }

    uint8_t effBright = cfg.brightnessPct;
    if (sleeping && cfg.sleepStyle == 1) {
        effBright = 14; // Ultra-dim smoldering night ember!
    } else if (cfg.autoNightDim && tmNow && isInSleepWindow(cfg, tmNow->tm_hour)) {
        if (effBright > 28) effBright = 28;
    }

    if (cfg.mode == MODE_SAURON || sleeping) {
        uint32_t t0 = micros();
        prepareSauronFrame(cfg, effBright, sleeping);
        s_accCpuUs += (micros() - t0);

        _tft->startWrite();
        int bufIdx = 0;
        for (int16_t y0 = 0; y0 < SCREEN_H; y0 += STRIP_H) {
            lgfx::LGFX_Sprite& sp = (bufIdx == 0 || !_stripBOk) ? _strip : _stripB;
            uint32_t tc = micros();
            drawSauronStrip(y0, (uint16_t*)sp.getBuffer()); // Runs in parallel with previous strip's DMA!
            if (s_alarmActive && (y0 == 0 || y0 == 200)) {
                bool flash = ((millis() / 180U) & 1U) != 0;
                uint16_t ringCol = flash ? COL_RED : COL_TEXT_HI;
                sp.drawCircle(CX, CY - y0, 117, ringCol);
                sp.drawCircle(CX, CY - y0, 115, ringCol);
                if (y0 == 200) {
                    sp.setFont(&fonts::Font2);
                    sp.setTextSize(1);
                    sp.setTextDatum(lgfx::middle_center);
                    sp.setTextColor(0x0000);
                    sp.drawString("! ALARM !", CX + 1, 221 - y0);
                    sp.setTextColor(ringCol);
                    sp.drawString("! ALARM !", CX, 220 - y0);
                }
            } else {
                if (cfg.sauronClock && !sleeping && tmNow && y0 == 200) {
                    char hm[8];
                    snprintf(hm, sizeof(hm), "%02d:%02d", tmNow->tm_hour, tmNow->tm_min);
                    sp.setFont(&fonts::Font2);
                    sp.setTextSize(1);
                    sp.setTextDatum(lgfx::middle_center);
                    sp.setTextColor(0x0000);
                    sp.drawString(hm, CX + 1, 217 - y0);
                    extern uint16_t sauronEmberText565();
                    sp.setTextColor(sauronEmberText565());
                    sp.drawString(hm, CX, 216 - y0);
                }

                // Subtle radar presence / proximity / armed-alarm HUD indicator (0=off, 1=ember dot, 2=proximity arc)
                if (!sleeping && cfg.ldHud > 0) {
                    uint32_t ms = millis();
                    // Top rim subtle 2px ruby dot when Eye Alarm is armed
                    if (y0 == 0 && cfg.ldAlarm) {
                        uint8_t pulse = 135 + (uint8_t)(85.0f * (0.5f + 0.5f * sinf(ms * 0.003f)));
                        uint16_t ruby = lgfx::color565(pulse, 12, 18);
                        sp.fillCircle(CX, 10 - y0, 2, ruby);
                    }
                    // Bottom rim subtle presence / proximity indicator when HLK-LD2410B detects someone
                    if (y0 == 200 && s_ldConnected && s_ldPresent) {
                        if (cfg.ldHud == 1) {
                            // Mode 1: Subtle breathing ember dot (stationary) -> bright pulsing gold-white dot (moving)
                            float breath = 0.5f + 0.5f * sinf(ms * (s_ldMoving ? 0.011f : 0.0028f));
                            if (s_ldMoving) {
                                uint8_t e = constrain((int)s_ldMoveEnergy, 30, 100);
                                uint8_t r = 255;
                                uint8_t g = (uint8_t)(145 + (e * 105) / 100 * breath);
                                uint8_t b = (uint8_t)(30 + (e * 130) / 100 * breath);
                                sp.fillCircle(CX, 230 - y0, 4, lgfx::color565(130, 45, 0));
                                sp.fillCircle(CX, 230 - y0, 3, lgfx::color565(r, g, b));
                            } else {
                                uint8_t r = (uint8_t)(110 + 95 * breath);
                                uint8_t g = (uint8_t)(35 + 45 * breath);
                                sp.fillCircle(CX, 230 - y0, 2, lgfx::color565(r, g, 4));
                            }
                        } else if (cfg.ldHud == 2) {
                            // Mode 2: Sleek 2px proximity arc along bottom bezel (r = 116..118)
                            int dCm = constrain((int)s_ldDistCm, 30, 400);
                            float prox = 1.0f - (float)(dCm - 30) / 370.0f; // 0.0 far .. 1.0 close
                            float halfSpan = 8.0f + prox * 34.0f;          // 16..84 deg arc
                            uint16_t arcCol = s_ldMoving
                                ? lgfx::color565(255, (uint8_t)(140 + 110 * prox), (uint8_t)(20 + 140 * prox))
                                : lgfx::color565((uint8_t)(150 + 90 * prox), (uint8_t)(65 + 75 * prox), 8);
                            sp.drawArc(CX, CY - y0, 118, 116, 90.0f - halfSpan, 90.0f + halfSpan, arcCol);
                        }
                    }
                }
            }
            uint32_t td = micros();
            s_accCpuUs += (td - tc);

            _tft->waitDMA();
            sp.pushSprite(_tft, 0, y0);
            s_accDmaUs += (micros() - td);
            bufIdx ^= 1;
        }
        uint32_t tw = micros();
        _tft->waitDMA();
        _tft->endWrite();
        s_accDmaUs += (micros() - tw);
        return;
    }

    _tft->startWrite();
    for (int16_t y0 = 0; y0 < SCREEN_H; y0 += STRIP_H) {
        switch (cfg.mode) {
            case MODE_CLOCK:
                drawClockStrip(y0, cfg, adsb, weather, tmNow);
                break;
            case MODE_FLIGHT:
                drawFlightStrip(y0, cfg, adsb, tmNow);
                break;
            case MODE_WEATHER:
                drawWeatherStrip(y0, weather, tmNow);
                break;
            case MODE_SYSTEM:
                drawSystemStrip(y0, adsb, weather, tmNow);
                break;
            case MODE_RADAR:
            default:
                drawRadarStrip(y0, cfg, adsb, tmNow, sweepDeg);
                break;
        }
        applyStripDimming(effBright);
        _strip.pushSprite(_tft, 0, y0);
        _tft->waitDMA();
    }
    _tft->endWrite();
}

// ============================================================================
// MODE 0: UPGRADED PLANE RADAR
// ============================================================================
void RadarView::drawRadarStrip(int16_t y0, const RadarConfig& cfg,
                               const AdsbState& adsb, const struct tm* tmNow, float sweepDeg) {
    _strip.fillSprite(COL_BG);

    const float pxPerKm = (float)RADAR_R / cfg.rangeKm;
    const int16_t r1 = RADAR_R / 2;

    // Animated radar sweep trail
    if (cfg.radarSweep) {
        static const float OFFSETS[4]  = { -14.0f, -9.0f, -4.5f, 0.0f };
        static const uint16_t COLS[4]  = { COL_SWEEP_LOW, COL_SWEEP_LOW, COL_SWEEP_MID, COL_SWEEP_HI };
        for (int k = 0; k < 4; ++k) {
            float rad = (sweepDeg + OFFSETS[k]) * 0.0174532925f;
            int16_t sx = CX + (int16_t)roundf(sinf(rad) * (RADAR_R - 1));
            int16_t sy = CY - (int16_t)roundf(cosf(rad) * (RADAR_R - 1)) - y0;
            _strip.drawLine(CX, CY - y0, sx, sy, COLS[k]);
        }
    }

    // Range rings & crosshairs
    _strip.drawCircle(CX, CY - y0, r1, COL_GRID);
    _strip.drawCircle(CX, CY - y0, RADAR_R, COL_GRID_OUT);
    _strip.drawFastHLine(CX - RADAR_R, CY - y0, RADAR_R * 2, COL_GRID);
    _strip.drawFastVLine(CX, CY - RADAR_R - y0, RADAR_R * 2, COL_GRID);

    for (int deg = 0; deg < 360; deg += 30) {
        float rad = deg * 0.0174532925f;
        int16_t x1 = CX + (int16_t)roundf(sinf(rad) * (RADAR_R - ((deg % 90 == 0) ? 6 : 3)));
        int16_t y1 = CY - (int16_t)roundf(cosf(rad) * (RADAR_R - ((deg % 90 == 0) ? 6 : 3))) - y0;
        int16_t x2 = CX + (int16_t)roundf(sinf(rad) * RADAR_R);
        int16_t y2 = CY - (int16_t)roundf(cosf(rad) * RADAR_R) - y0;
        _strip.drawLine(x1, y1, x2, y2, COL_GRID_OUT);
    }

    // Half-range ring label
    _strip.setFont(&fonts::Font0);
    _strip.setTextSize(1);
    _strip.setTextDatum(lgfx::top_left);
    _strip.setTextColor(COL_GRID_OUT);
    char rBuf[12];
    float dispHalf = (cfg.useMiles ? cfg.rangeKm * 0.621371f : cfg.rangeKm) * 0.5f;
    snprintf(rBuf, sizeof(rBuf), "%.0f", dispHalf);
    _strip.drawString(rBuf, CX + 3, CY - r1 + 2 - y0);

    // Compass letters
    _strip.setTextDatum(lgfx::middle_center);
    _strip.setTextColor(COL_TEXT_DIM);
    _strip.drawString("S", CX, CY + RADAR_R + 7 - y0);
    _strip.drawString("Z", CX - RADAR_R - 7, CY - y0);
    _strip.drawString("V", CX + RADAR_R + 7, CY - y0);
    _strip.setTextColor(COL_ORANGE);
    _strip.drawString("N", CX, CY - RADAR_R - 7 - y0);

    // Runways
    if (cfg.showRunways) {
        const double cosHome = cos(cfg.lat * 0.017453292519943295);
        for (const auto& rw : RUNWAYS) {
            float dx1 = (float)((rw.lon1 - cfg.lon) * 0.017453292519943295 * cosHome * 6371.0);
            float dy1 = (float)((rw.lat1 - cfg.lat) * 0.017453292519943295 * 6371.0);
            float dx2 = (float)((rw.lon2 - cfg.lon) * 0.017453292519943295 * cosHome * 6371.0);
            float dy2 = (float)((rw.lat2 - cfg.lat) * 0.017453292519943295 * 6371.0);
            if (sqrtf(dx1 * dx1 + dy1 * dy1) > cfg.rangeKm * 1.1f) continue;
            int16_t x1 = CX + (int16_t)roundf(dx1 * pxPerKm);
            int16_t y1 = CY - (int16_t)roundf(dy1 * pxPerKm) - y0;
            int16_t x2 = CX + (int16_t)roundf(dx2 * pxPerKm);
            int16_t y2 = CY - (int16_t)roundf(dy2 * pxPerKm) - y0;
            _strip.drawLine(x1, y1, x2, y2, COL_RUNWAY);
        }
    }

    // Center home crosshair dot
    _strip.fillCircle(CX, CY - y0, 2, COL_HOME);

    // Aircraft jet icons + velocity vectors + labels
    const size_t maxLabels = 9;
    for (size_t i = 0; i < adsb.count; ++i) {
        const Aircraft& ac = adsb.list[i];
        int16_t px = CX + (int16_t)roundf(ac.dxKm * pxPerKm);
        int16_t py = CY - (int16_t)roundf(ac.dyKm * pxPerKm);
        int32_t rx = px - CX;
        int32_t ry = py - CY;
        if (rx * rx + ry * ry > (int32_t)RADAR_R * RADAR_R) continue;

        uint16_t col = altitudeColor(ac);

        // Velocity vector line ahead of aircraft
        if (ac.speedKt > 40) {
            float rad = ac.trackDeg * 0.0174532925f;
            float vecLen = constrain(ac.speedKt / 45.0f, 6.0f, 14.0f);
            int16_t vx = px + (int16_t)roundf(sinf(rad) * vecLen);
            int16_t vy = py - (int16_t)roundf(cosf(rad) * vecLen) - y0;
            _strip.drawLine(px, py - y0, vx, vy, COL_GRID_OUT);
        }

        drawJetSilhouette(px, py - y0, ac.trackDeg, (i == 0) ? 1.05f : 0.85f, col);

        if (i < maxLabels) {
            bool labelLeft = (px > CX + 36);
            int16_t lx = labelLeft ? (px - 8) : (px + 8);
            int16_t ly = py - y0;
            _strip.setFont(&fonts::Font0);
            _strip.setTextDatum(labelLeft ? lgfx::middle_right : lgfx::middle_left);
            _strip.setTextColor(col);

            char lbl[20];
            if (ac.onGround) {
                snprintf(lbl, sizeof(lbl), "%s GND", ac.callsign);
            } else if (ac.altFt > 0) {
                char vr = (ac.vertRateFpm > 250) ? '+' : ((ac.vertRateFpm < -250) ? '-' : '\0');
                if (vr) snprintf(lbl, sizeof(lbl), "%s %d%c", ac.callsign, (int)(ac.altFt / 100), vr);
                else    snprintf(lbl, sizeof(lbl), "%s %d", ac.callsign, (int)(ac.altFt / 100));
            } else {
                snprintf(lbl, sizeof(lbl), "%s", ac.callsign);
            }
            _strip.drawString(lbl, lx, ly);
        }
    }

    // Top HUD: HH:MM
    _strip.setFont(&fonts::Font0);
    _strip.setTextDatum(lgfx::middle_center);
    if (tmNow) {
        char hm[8];
        snprintf(hm, sizeof(hm), "%02d:%02d", tmNow->tm_hour, tmNow->tm_min);
        _strip.setTextColor(COL_TEXT_HI);
        _strip.drawString(hm, CX, 7 - y0);
    }

    // Bottom HUD: closest flight or range summary
    char bottomBuf[28];
    if (adsb.count > 0) {
        const Aircraft& c0 = adsb.list[0];
        float d = cfg.useMiles ? (c0.distKm * 0.621371f) : c0.distKm;
        snprintf(bottomBuf, sizeof(bottomBuf), "%s %.0f%s (%u)",
                 c0.callsign, d, cfg.useMiles ? "mi" : "km", (unsigned)adsb.count);
        _strip.setTextColor(COL_CYAN);
    } else {
        float r = cfg.useMiles ? (cfg.rangeKm * 0.621371f) : cfg.rangeKm;
        snprintf(bottomBuf, sizeof(bottomBuf), "0 AC | %.0f%s", r, cfg.useMiles ? "mi" : "km");
        _strip.setTextColor(COL_TEXT_DIM);
    }
    _strip.drawString(bottomBuf, CX + 4, 232 - y0);

    uint16_t dotCol = COL_GREEN;
    if (adsb.lastError[0] != '\0') dotCol = COL_RED;
    else if (adsb.lastOkMs == 0)   dotCol = COL_YELLOW;
    _strip.fillCircle(CX - 48, 232 - y0, 2, dotCol);
}

// ============================================================================
// MODE 1: PURE DIGITAL CLOCK (NO ANALOG HANDS)
// ============================================================================
void RadarView::drawClockStrip(int16_t y0, const RadarConfig& cfg, const AdsbState& adsb,
                               const WeatherState& weather, const struct tm* tmNow) {
    _strip.fillSprite(COL_BG);

    int curSec = tmNow ? tmNow->tm_sec : -1;

    // 60-second glowing bezel progress ring
    for (int i = 0; i < 60; ++i) {
        float rad = i * 6.0f * 0.0174532925f;
        bool major = (i % 5 == 0);
        int16_t rIn  = major ? 105 : 109;
        int16_t rOut = 115;
        int16_t x1 = CX + (int16_t)roundf(sinf(rad) * rIn);
        int16_t y1 = CY - (int16_t)roundf(cosf(rad) * rIn) - y0;
        int16_t x2 = CX + (int16_t)roundf(sinf(rad) * rOut);
        int16_t y2 = CY - (int16_t)roundf(cosf(rad) * rOut) - y0;

        uint16_t col = COL_GRID;
        if (curSec >= 0 && i <= curSec) {
            col = (i == curSec) ? COL_ORANGE : (major ? COL_CYAN : COL_GRID_OUT);
        }
        _strip.drawLine(x1, y1, x2, y2, col);
        if (i == curSec) {
            int16_t dx = CX + (int16_t)roundf(sinf(rad) * 110);
            int16_t dy = CY - (int16_t)roundf(cosf(rad) * 110) - y0;
            _strip.fillCircle(dx, dy, 3, COL_CYAN);
        }
    }

    // Top row: Day + Date (Font2 crisp sans-serif)
    _strip.setTextSize(1);
    _strip.setTextDatum(lgfx::middle_center);
    if (tmNow) {
        char dateLine[32];
        const char* dayName = CZ_DAYS_SHORT[tmNow->tm_wday % 7];
        snprintf(dateLine, sizeof(dateLine), "%s  %02d.%02d.%04d",
                 dayName, tmNow->tm_mday, tmNow->tm_mon + 1, tmNow->tm_year + 1900);
        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_CYAN);
        _strip.drawString(dateLine, CX, 46 - y0);
    } else {
        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString("SYNCHRONIZACE NTP...", CX, 46 - y0);
    }

    // Hero Digital Time: HH:MM in smooth 48px Font6 + :SS in crisp 26px Font4
    char hmBuf[8]  = "--:--";
    char secBuf[6] = "00";
    if (tmNow) {
        snprintf(hmBuf, sizeof(hmBuf), "%02d:%02d", tmNow->tm_hour, tmNow->tm_min);
        snprintf(secBuf, sizeof(secBuf), "%02d", tmNow->tm_sec);
    }

    _strip.setFont(&fonts::Font6);
    _strip.setTextDatum(lgfx::middle_right);
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(hmBuf, 165, 98 - y0);

    _strip.setFont(&fonts::Font4);
    _strip.setTextDatum(lgfx::middle_left);
    _strip.setTextColor(COL_CYAN);
    _strip.drawString(secBuf, 171, 106 - y0);

    // Subtle accent divider
    _strip.drawFastHLine(42, 134 - y0, 156, COL_GRID_OUT);

    // Lower row 1: Weather mini-widget with vector icon
    if (weather.valid) {
        drawWeatherIcon(58, 156 - y0, 12, weather.wmoCode, weather.isDay);
        char wLine[28];
        snprintf(wLine, sizeof(wLine), "%.1f C  %s", weather.tempC, weatherCodeText(weather.wmoCode));
        _strip.setFont(&fonts::Font2);
        _strip.setTextDatum(lgfx::middle_left);
        _strip.setTextColor(tempColor(weather.tempC));
        _strip.drawString(wLine, 78, 156 - y0);
    } else {
        _strip.setFont(&fonts::Font2);
        _strip.setTextDatum(lgfx::middle_center);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString("Pocasi: nacitam...", CX, 156 - y0);
    }

    // Lower row 2: Live aviation mini-ticker
    _strip.setFont(&fonts::Font2);
    if (adsb.count > 0) {
        const Aircraft& ac = adsb.list[0];
        drawJetSilhouette(58, 186 - y0, 45.0f, 0.9f, COL_GREEN);
        char aLine[28];
        float d = cfg.useMiles ? (ac.distKm * 0.621371f) : ac.distKm;
        if (adsb.count > 1) {
            snprintf(aLine, sizeof(aLine), "%s %.0f%s (+%u)",
                     ac.callsign, d, cfg.useMiles ? "mi" : "km", (unsigned)(adsb.count - 1));
        } else {
            snprintf(aLine, sizeof(aLine), "%s  %.1f %s",
                     ac.callsign, d, cfg.useMiles ? "mi" : "km");
        }
        _strip.setTextDatum(lgfx::middle_left);
        _strip.setTextColor(COL_TEXT_HI);
        _strip.drawString(aLine, 74, 186 - y0);
    } else {
        _strip.setTextDatum(lgfx::middle_center);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString("V okoli klid (0 letadel)", CX, 186 - y0);
    }
}

// ============================================================================
// MODE 2: CLOSEST FLIGHT CARD (COCKPIT VIEW)
// ============================================================================
void RadarView::drawFlightStrip(int16_t y0, const RadarConfig& cfg,
                                const AdsbState& adsb, const struct tm* tmNow) {
    _strip.fillSprite(COL_BG);
    _strip.drawCircle(CX, CY - y0, 115, COL_GRID_OUT);
    _strip.drawCircle(CX, CY - y0, 111, COL_GRID);

    _strip.setTextSize(1);
    _strip.setTextDatum(lgfx::middle_center);

    if (adsb.count == 0) {
        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_CYAN);
        _strip.drawString("BLIZKY LET", CX, 46 - y0);

        drawJetSilhouette(CX, 98 - y0, 45.0f, 2.0f, COL_GRID_OUT);

        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_TEXT_HI);
        _strip.drawString("Zadna letadla v dosahu", CX, 142 - y0);

        char rLine[24];
        snprintf(rLine, sizeof(rLine), "Okruh %.0f km", cfg.rangeKm);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString(rLine, CX, 166 - y0);
        return;
    }

    const Aircraft& ac = adsb.list[0];
    uint16_t col = altitudeColor(ac);

    // Outer bearing pointer showing where to look in the sky!
    float bRad = ac.bearingDeg * 0.0174532925f;
    int16_t bx = CX + (int16_t)roundf(sinf(bRad) * 112.0f);
    int16_t by = CY - (int16_t)roundf(cosf(bRad) * 112.0f) - y0;
    _strip.fillCircle(bx, by, 5, col);

    // Top badge: 1 / N + HH:MM
    char topBuf[28];
    if (tmNow) {
        snprintf(topBuf, sizeof(topBuf), "LET 1/%u  |  %02d:%02d",
                 (unsigned)adsb.count, tmNow->tm_hour, tmNow->tm_min);
    } else {
        snprintf(topBuf, sizeof(topBuf), "NEJBLIZSI LET (1/%u)", (unsigned)adsb.count);
    }
    _strip.setFont(&fonts::Font0);
    _strip.setTextColor(COL_TEXT_DIM);
    _strip.drawString(topBuf, CX, 30 - y0);

    // Hero Callsign
    _strip.setFont(&fonts::Font4);
    _strip.setTextColor(col);
    _strip.drawString(ac.callsign, CX, 60 - y0);

    // Aircraft Type + Registration
    char typeReg[28];
    if (ac.type[0] && ac.reg[0]) {
        snprintf(typeReg, sizeof(typeReg), "%s  |  %s", ac.type, ac.reg);
    } else if (ac.type[0]) {
        snprintf(typeReg, sizeof(typeReg), "Typ: %s", ac.type);
    } else if (ac.reg[0]) {
        snprintf(typeReg, sizeof(typeReg), "Reg: %s", ac.reg);
    } else {
        snprintf(typeReg, sizeof(typeReg), "ICAO %s", ac.hex);
    }
    _strip.setFont(&fonts::Font2);
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(typeReg, CX, 88 - y0);

    _strip.drawFastHLine(44, 104 - y0, 152, COL_GRID_OUT);

    // Distance + Cardinal Bearing from home
    char distLine[28];
    if (cfg.useMiles) {
        snprintf(distLine, sizeof(distLine), "%.1f mi  (%s %.0f)",
                 ac.distKm * 0.621371f, bearingCardinalCz(ac.bearingDeg), ac.bearingDeg);
    } else {
        snprintf(distLine, sizeof(distLine), "%.1f km   smer %s",
                 ac.distKm, bearingCardinalCz(ac.bearingDeg));
    }
    _strip.setFont(&fonts::Font2);
    _strip.setTextColor(COL_GREEN);
    _strip.drawString(distLine, CX, 122 - y0);

    // Altitude in meters + FL + vertical rate
    char altLine[32];
    if (ac.onGround) {
        snprintf(altLine, sizeof(altLine), "Na zemi (GND)");
    } else {
        int32_t altM = (int32_t)roundf(ac.altFt * 0.3048f);
        const char* vr = (ac.vertRateFpm > 250) ? " ^" : ((ac.vertRateFpm < -250) ? " v" : "");
        snprintf(altLine, sizeof(altLine), "%ld m  (FL%03d)%s",
                 (long)altM, (int)(ac.altFt / 100), vr);
    }
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(altLine, CX, 148 - y0);

    // Speed in km/h + heading
    int spdKmh = (int)roundf(ac.speedKt * 1.852f);
    char spdLine[32];
    if (cfg.useMiles) {
        snprintf(spdLine, sizeof(spdLine), "%d kt  |  kurz %.0f", ac.speedKt, ac.trackDeg);
    } else {
        snprintf(spdLine, sizeof(spdLine), "%d km/h  |  kurz %.0f", spdKmh, ac.trackDeg);
    }
    _strip.setTextColor(COL_CYAN);
    _strip.drawString(spdLine, CX, 172 - y0);

    // Mini jet showing aircraft heading at bottom
    drawJetSilhouette(CX, 204 - y0, ac.trackDeg, 1.3f, col);
}

// ============================================================================
// MODE 3: WEATHER STATION + 3-DAY FORECAST
// ============================================================================
void RadarView::drawWeatherStrip(int16_t y0, const WeatherState& weather, const struct tm* tmNow) {
    _strip.fillSprite(COL_BG);

    uint16_t col = weather.valid ? tempColor(weather.tempC) : COL_GRID_OUT;
    _strip.drawArc(CX, CY - y0, 115, 110, 135, 45, COL_GRID);
    if (weather.valid) {
        float norm = constrain((weather.tempC + 15.0f) / 50.0f, 0.02f, 1.0f);
        float endAng = 135.0f + norm * 270.0f;
        if (endAng >= 360.0f) endAng -= 360.0f;
        _strip.drawArc(CX, CY - y0, 115, 110, 135, endAng, col);
    }

    _strip.setTextSize(1);
    _strip.setTextDatum(lgfx::middle_center);

    // Top clock
    if (tmNow) {
        char hm[16];
        snprintf(hm, sizeof(hm), "POCASI  %02d:%02d", tmNow->tm_hour, tmNow->tm_min);
        _strip.setFont(&fonts::Font0);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString(hm, CX, 24 - y0);
    }

    if (!weather.valid) {
        _strip.setFont(&fonts::Font4);
        _strip.setTextColor(COL_YELLOW);
        _strip.drawString("Nacitam...", CX, CY - y0);
        return;
    }

    // Vector weather icon + large temperature
    drawWeatherIcon(64, 68 - y0, 20, weather.wmoCode, weather.isDay);

    char tVal[12];
    snprintf(tVal, sizeof(tVal), "%.1f", weather.tempC);
    _strip.setFont(&fonts::Font6);
    _strip.setTextDatum(lgfx::middle_right);
    _strip.setTextColor(col);
    _strip.drawString(tVal, 184, 70 - y0);

    // Crisp degree circle + C
    _strip.drawCircle(191, 54 - y0, 3, col);
    _strip.setFont(&fonts::Font2);
    _strip.setTextDatum(lgfx::middle_left);
    _strip.drawString("C", 196, 60 - y0);

    // Condition + Feels like
    char condLine[36];
    snprintf(condLine, sizeof(condLine), "%s  (pocit %.0fC)",
             weatherCodeText(weather.wmoCode), weather.feelsLikeC);
    _strip.setFont(&fonts::Font2);
    _strip.setTextDatum(lgfx::middle_center);
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(condLine, CX, 108 - y0);

    // Humidity, wind, pressure
    char statLine[40];
    snprintf(statLine, sizeof(statLine), "%d%% vlh  |  %.0f km/h  |  %.0f hPa",
             weather.humidityPct, weather.windKmh, weather.pressureHpa);
    _strip.setFont(&fonts::Font0);
    _strip.setTextColor(COL_CYAN);
    _strip.drawString(statLine, CX, 129 - y0);

    _strip.drawFastHLine(36, 142 - y0, 168, COL_GRID_OUT);

    // 3-Day Forecast columns at bottom
    static const char* DAY_LBL[3] = { "DNES", "ZITRA", "+2 DNY" };
    static const int16_t COL_X[3] = { 66, 120, 174 };
    for (int i = 0; i < 3; ++i) {
        int16_t cx = COL_X[i];
        _strip.setFont(&fonts::Font0);
        _strip.setTextDatum(lgfx::middle_center);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString(DAY_LBL[i], cx, 154 - y0);

        drawWeatherIcon(cx, 172 - y0, 9, weather.days[i].wmoCode, true);

        char mm[16];
        snprintf(mm, sizeof(mm), "%.0f/%.0f", weather.days[i].tempMinC, weather.days[i].tempMaxC);
        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_TEXT_HI);
        _strip.drawString(mm, cx, 194 - y0);
    }
}

// ============================================================================
// MODE 4: SYSTEM & NETWORK GAUGE
// ============================================================================
void RadarView::drawSystemStrip(int16_t y0, const AdsbState& adsb,
                                const WeatherState& weather, const struct tm* tmNow) {
    _strip.fillSprite(COL_BG);

    int rssi = WiFi.RSSI();
    float rssiNorm = constrain((rssi + 100) / 55.0f, 0.05f, 1.0f);
    uint16_t rssiCol = (rssi > -67) ? COL_GREEN : (rssi > -80 ? COL_YELLOW : COL_RED);

    _strip.drawArc(CX, CY - y0, 115, 110, 135, 45, COL_GRID);
    float endAng = 135.0f + rssiNorm * 270.0f;
    if (endAng >= 360.0f) endAng -= 360.0f;
    _strip.drawArc(CX, CY - y0, 115, 110, 135, endAng, rssiCol);

    _strip.setTextSize(1);
    _strip.setTextDatum(lgfx::middle_center);

    if (tmNow) {
        char hm[16];
        snprintf(hm, sizeof(hm), "%02d:%02d:%02d", tmNow->tm_hour, tmNow->tm_min, tmNow->tm_sec);
        _strip.setFont(&fonts::Font2);
        _strip.setTextColor(COL_TEXT_DIM);
        _strip.drawString(hm, CX, 32 - y0);
    }

    _strip.setFont(&fonts::Font4);
    _strip.setTextColor(COL_CYAN);
    _strip.drawString("ESP32-C3", CX, 60 - y0);

    _strip.setFont(&fonts::Font2);
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(WiFi.localIP().toString().c_str(), CX, 88 - y0);

    _strip.drawFastHLine(44, 104 - y0, 152, COL_GRID_OUT);

    char bWifi[32];
    snprintf(bWifi, sizeof(bWifi), "WiFi: %d dBm (%.0f%%)", rssi, rssiNorm * 100.0f);
    _strip.setTextColor(rssiCol);
    _strip.drawString(bWifi, CX, 120 - y0);

    float cpuTemp = temperatureRead();
    char bHw[36];
    snprintf(bHw, sizeof(bHw), "RAM: %u KB  |  CPU %.0fC",
             (unsigned)(ESP.getFreeHeap() / 1024), cpuTemp);
    _strip.setTextColor(COL_TEXT_HI);
    _strip.drawString(bHw, CX, 142 - y0);

    uint32_t up = millis() / 1000;
    uint32_t h = up / 3600;
    uint32_t m = (up % 3600) / 60;
    uint32_t s = up % 60;
    char bUp[32];
    if (h > 0) snprintf(bUp, sizeof(bUp), "Uptime: %uh %02um %02us", (unsigned)h, (unsigned)m, (unsigned)s);
    else       snprintf(bUp, sizeof(bUp), "Uptime: %um %02us", (unsigned)m, (unsigned)s);
    _strip.setTextColor(COL_TEXT_DIM);
    _strip.drawString(bUp, CX, 164 - y0);

    char bApi[36];
    snprintf(bApi, sizeof(bApi), "ADS-B: %u AC  |  WX: %s",
             (unsigned)adsb.count, weather.valid ? "OK" : "--");
    _strip.setFont(&fonts::Font0);
    _strip.setTextColor(COL_GREEN);
    _strip.drawString(bApi, CX, 188 - y0);
}

// ============================================================================
// MODE 5: ULTRA-SMOOTH ~42 FPS PING-PONG DMA + SUBPIXEL AA EYE OF SAURON
// ============================================================================
static uint8_t  s_themeR[6][256], s_themeG[6][256], s_themeB[6][256];
static uint16_t s_pupilPresets[4][288];
static int16_t  s_pupilHalfH4Presets[4] = { 66 * 4, 64 * 4, 71 * 4, 38 * 4 };
static uint16_t s_firePal[256];
static uint8_t  s_lastPalBright = 255;
static uint8_t  s_palFrom       = 0;
static uint8_t  s_palTo         = 0;
static float    s_palBlend      = 1.0f;
static uint16_t s_lastPalMixKey = 0xFFFF;
static uint8_t  s_pupFrom       = 0;
static uint8_t  s_pupTo         = 0;
static float    s_pupBlend      = 1.0f;
static uint16_t s_lastPupMixKey = 0xFFFF;
static uint32_t s_nextRandPalMs = 7000;
static uint32_t s_nextRandPupMs = 5500;
static uint8_t  s_isqrtLut[2048];
static uint8_t  s_smoothNoise[128 * 128]; // 16 KB pre-filtered seamless Perlin-like noise!
static uint8_t  s_octantAng[64 * 64];     // 4 KB zero-division atan2 lookup!
static uint8_t  s_baseHeatLut[256];       // Zero-branch radial flame curve!
static int8_t   s_fiberLut[512];
static uint16_t s_lidCurveLut[240];       // Precomputed once at boot (no soft-fp powf per frame!)
static uint16_t s_slitShapeLut[288];      // Precomputed once at boot (no soft-fp powf per frame!)
static int16_t  s_lidTop16[240];          // 1/16-px subpixel eyelid top
static int16_t  s_lidBot16[240];          // 1/16-px subpixel eyelid bottom
static int16_t  s_slitHalfW16Lut[288];    // Quarter-pixel vertical cat-slit LUT (0..71.75 px)

static float    s_gazePosX      = 0.0f;
static float    s_gazePosY      = 0.0f;
static float    s_gazeVelX      = 0.0f;
static float    s_gazeVelY      = 0.0f;
static float    s_gazeTargetX   = 0.0f;
static float    s_gazeTargetY   = 0.0f;
static float    s_lidTopCur     = 1.00f;
static float    s_lidBotCur     = 1.00f;
static float    s_lidTopVel     = 0.0f;
static float    s_lidBotVel     = 0.0f;
static float    s_browTiltCur   = 0.0f; // Asymmetric slanted dragon brow (-1..+1)
static float    s_slitTiltCur   = 0.0f; // Reptile slit tilt (-1..+1)
static float    s_flamePhase1   = 0.0f;
static float    s_flamePhase2   = 0.0f;
static float    s_flamePhaseRad = 0.0f;

static int32_t  s_eyeCenterX16  = 120 * 16;
static int32_t  s_eyeCenterY16  = 120 * 16;
static int32_t  s_slitTiltFp4   = 0;
static int32_t  s_slitHalfH4    = 66 * 4; // in quarter-pixels
static int16_t  s_rageBoost     = 0;
static int16_t  s_heatExtra     = 0;
static uint32_t s_lastFrameUs   = 0;
static uint32_t s_rngState      = 0xCAFEBABEUL;
static uint32_t s_nextGazeMs    = 0;
static uint32_t s_nextBlinkMs   = 5200;
static uint32_t s_secondBlinkMs = 0;      // For rapid reptile double-blink!
static uint32_t s_fpsCounter    = 0;
static uint32_t s_fpsLastLogMs  = 0;

// Interactive Web / Smartphone Touchpad + Autonomous Cinema Director state
static volatile float    s_manualX        = 0.0f;
static volatile float    s_manualY        = 0.0f;
static volatile uint32_t s_manualUntilMs  = 0;
static volatile bool     s_holdGaze       = false;
static volatile bool     s_forceBlink     = false;
static volatile int      s_expression     = 0; // 0=Idle, 1=Squint, 2=Fury, 3=Glare, 4=Drowsy
static volatile int      s_activeAction   = 0; // 0=None, 1=RingLock, 2=Searchlight, 3=DoubleTake, 4=Heartbeat, 5=Collapse, 6=DragonRoll
static volatile uint32_t s_actionStartMs  = 0;
static volatile uint32_t s_actionEndMs    = 0;
static volatile bool     s_autoDirector   = true; // Automatic alternation ON by default!
static volatile int      s_sleepOverride  = 0;    // 0=Auto schedule, 1=Force Sleep, 2=Force Awake
static volatile uint32_t s_tempWakeUntilMs = 0;   // Touchpad wake-up timer during sleep
static int               s_lastSchedState = -1;
static uint32_t          s_nextDirectorMs = 9000;
static int               s_lastAutoScene  = -1;

// HLK-LD2410B 24 GHz mmWave Radar live interaction & Eye Alarm state
static bool              s_ldPrevPresent  = false;
static uint32_t          s_ldLastPresMs   = 0;
static volatile uint32_t s_alarmUntilMs   = 0;
static uint32_t          s_alarmCount     = 0;
static char              s_lastAlarmStr[16] = "—";

static void startCinematicAction(int act, uint32_t now);

void RadarView::sauronTriggerAlarm(bool active, const struct tm* tmNow) {
    uint32_t now = millis();
    if (active) {
        if (!s_alarmActive) {
            s_alarmCount++;
            if (tmNow) {
                snprintf(s_lastAlarmStr, sizeof(s_lastAlarmStr), "%02d:%02d:%02d",
                         tmNow->tm_hour, tmNow->tm_min, tmNow->tm_sec);
            } else {
                snprintf(s_lastAlarmStr, sizeof(s_lastAlarmStr), "po %lus", (unsigned long)(now / 1000UL));
            }
        }
        s_alarmActive  = true;
        s_alarmUntilMs = now + 10000UL; // 10 seconds siren burst (extends while motion continues)
        s_tempWakeUntilMs = now + 45000UL;
    } else {
        s_alarmActive  = false;
        s_alarmUntilMs = 0;
    }
}

void RadarView::sauronGetAlarmInfo(bool& outActive, uint32_t& outCount, const char*& outLastTime) {
    outActive   = s_alarmActive;
    outCount    = s_alarmCount;
    outLastTime = s_lastAlarmStr;
}

void RadarView::sauronUpdateRadar(const RadarConfig& cfg, const LD2410State& ld, const struct tm* tmNow) {
    uint32_t now = millis();
    s_ldConnected  = ld.connected;
    s_ldPresent    = ld.present;
    s_ldMoving     = ld.moving;
    s_ldDistCm     = ld.detectDistCm;
    s_ldMoveEnergy = ld.moveEnergy;
    if (ld.present) s_ldLastPresMs = now;

    // Expire alarm when timer finishes
    if (s_alarmActive && (int32_t)(now - s_alarmUntilMs) >= 0) {
        s_alarmActive = false;
    }

    if (!ld.connected) {
        s_ldPrevPresent = false;
        return;
    }

    // 1. Eye Alarm trigger on motion within configured range
    if (cfg.ldAlarm && ld.moving && ld.moveEnergy >= 35 &&
        ld.detectDistCm > 0 && ld.detectDistCm <= cfg.ldAlarmCm) {
        sauronTriggerAlarm(true, tmNow);
    }

    // 2. Wake-up "I See You!" reaction when someone enters an empty room
    if (ld.present && !s_ldPrevPresent && cfg.ldReact && !s_alarmActive) {
        if (s_activeAction == 0) {
            startCinematicAction(1, now); // "Vidim te! (Prsten)" lock-on!
        }
    }
    s_ldPrevPresent = ld.present;
}

uint16_t sauronEmberText565() {
    return __builtin_bswap16(s_firePal[205]);
}

void RadarView::sauronSetSleepOverride(int ovr) {
    if (ovr >= 0 && ovr <= 2) {
        s_sleepOverride = ovr;
        s_tempWakeUntilMs = 0;
    }
}

bool RadarView::isCurrentlySleeping(const RadarConfig& cfg, const struct tm* tmNow, int& outOverride) {
    uint32_t now = millis();
    bool schedSleep = (tmNow != nullptr) && isInSleepWindow(cfg, tmNow->tm_hour);
    int curSched = schedSleep ? 1 : 0;
    // Automatically clear manual override when crossing 22:00 or 07:00 schedule boundary!
    if (s_lastSchedState != -1 && curSched != s_lastSchedState) {
        s_sleepOverride = 0;
    }
    if (tmNow != nullptr) s_lastSchedState = curSched;

    outOverride = s_sleepOverride;
    if (s_alarmActive) return false; // Eye Alarm ALWAYS wakes the eye immediately!
    if ((int32_t)(s_tempWakeUntilMs - now) > 0) return false;
    if (s_sleepOverride == 1) return true;
    if (s_sleepOverride == 2) return false;
    if (schedSleep) return true;

    // Radar Auto-Sleep: if HLK-LD2410B is connected and room is empty for >= ldIdleS seconds, sleep!
    if (s_ldConnected && cfg.ldAutoSleep && !s_ldPresent && now > 15000UL) {
        uint32_t emptyMs = now - s_ldLastPresMs;
        if (emptyMs >= (uint32_t)cfg.ldIdleS * 1000UL) {
            return true;
        }
    }
    return false;
}

static const char* sauronSceneLabel(int act, int expr) {
    switch (act) {
        case 1: return "Vidim te! (Prsten)";
        case 2: return "Majak Barad-dur";
        case 3: return "Dvojity zaskub";
        case 4: return "Tep Prstenu";
        case 5: return "Otres Hory osudu";
        case 6: return "Draci skleb";
        case 7: return "Hypnoza Palantiru";
        case 8: return "Zachvat vzteku";
        default: break;
    }
    switch (expr) {
        case 1: return "Primhoureni";
        case 2: return "Besnici zar";
        case 3: return "Temny hnev";
        case 4: return "Drimajici zar";
        default: return "Klid / Patrani";
    }
}

static void startCinematicAction(int act, uint32_t now) {
    s_activeAction  = act;
    s_actionStartMs = now;
    switch (act) {
        case 1: s_actionEndMs = now + 5200UL; break; // Ring Lock-On ("I See You!")
        case 2: s_actionEndMs = now + 8500UL; break; // Mordor Searchlight Sweep
        case 3: s_actionEndMs = now + 4000UL; break; // Suspicious Double-Take + Double-Blink
        case 4: s_actionEndMs = now + 6800UL; break; // Hypnotic Ring Heartbeat
        case 5: s_actionEndMs = now + 6200UL; break; // Mount Doom Collapse / Panic
        case 6: s_actionEndMs = now + 5400UL; break; // Asymmetric Dragon Roll & Scowl
        case 7: s_actionEndMs = now + 6000UL; break; // Palantir Hypnotic Vortex
        case 8: s_actionEndMs = now + 4200UL; break; // Berserk Predator Frenzy
        default: s_activeAction = 0; s_actionEndMs = 0; break;
    }
}

void RadarView::sauronAction(int actionId, int autoDirToggle) {
    uint32_t now = millis();
    if (autoDirToggle == 0 || autoDirToggle == 1) {
        s_autoDirector = (autoDirToggle != 0);
        if (s_autoDirector) s_nextDirectorMs = now + 3500UL;
    }
    if (actionId >= 1 && actionId <= 8) {
        s_tempWakeUntilMs = now + 45000UL;
        startCinematicAction(actionId, now);
        s_nextDirectorMs = s_actionEndMs + (uint32_t)random(7000, 13000);
    } else if (actionId == 0) {
        s_activeAction = 0;
    }
}

void RadarView::sauronGetInfo(int& outExpr, int& outAction, bool& outAutoDir, const char*& outLabel,
                              uint8_t& outLivePal, uint8_t& outLivePup) {
    outExpr    = s_expression;
    outAction  = s_activeAction;
    outAutoDir = s_autoDirector;
    outLabel   = sauronSceneLabel(s_activeAction, s_expression);
    outLivePal = s_palTo;
    outLivePup = s_pupTo;
}

void RadarView::sauronControl(float normX, float normY, bool hasGaze, bool releaseGaze,
                              bool holdGaze, bool hasHold, bool triggerBlink, int expr) {
    uint32_t now = millis();
    if (hasHold) {
        s_holdGaze = holdGaze;
        s_manualUntilMs = holdGaze ? (now + 3600000UL) : (now + 400UL);
    }
    if (hasGaze) {
        s_tempWakeUntilMs = now + 45000UL; // Touching pad wakes sleeping eye for 45s!
        s_activeAction = 0; // Manual touch overrides current choreography
        s_manualX = constrain(normX, -1.0f, 1.0f) * 38.0f;
        s_manualY = constrain(normY, -1.0f, 1.0f) * 26.0f;
        s_manualUntilMs = s_holdGaze ? (now + 3600000UL) : (now + 2600UL);
    }
    if (releaseGaze && !s_holdGaze) {
        s_manualUntilMs = now + 1600UL;
    }
    if (triggerBlink) {
        s_forceBlink = true;
    }
    if (expr >= 0 && expr <= 4) {
        s_activeAction = 0;
        s_expression = expr;
        s_nextDirectorMs = now + (uint32_t)random(9000, 15000);
    }
}

static inline uint32_t fastRand() {
    uint32_t x = s_rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rngState = x;
    return x;
}

struct PalStop { uint8_t idx, r, g, b; };

static const PalStop PAL_THEMES[6][9] = {
    // 0: Mordor (Classic Eye of Sauron)
    { {0,0,0,0}, {20,20,4,6}, {52,96,8,2}, {92,188,24,0}, {134,245,72,0}, {174,255,148,0}, {210,255,218,22}, {238,255,248,118}, {255,255,255,215} },
    // 1: Ringwraith / Morgul Violet
    { {0,0,0,0}, {20,12,2,26}, {52,55,6,105}, {92,118,16,195}, {134,185,42,248}, {174,232,102,255}, {210,250,175,255}, {238,255,228,255}, {255,255,255,255} },
    // 2: Blue Ice-Fire / White Walker
    { {0,0,0,0}, {20,2,8,28}, {52,4,36,112}, {92,8,92,205}, {134,18,165,252}, {174,68,225,255}, {210,148,248,255}, {238,218,255,255}, {255,255,255,255} },
    // 3: Necromancer of Dol Guldur (Fel Green)
    { {0,0,0,0}, {20,2,18,6}, {52,6,72,14}, {92,18,148,24}, {134,58,218,22}, {174,135,252,28}, {210,205,255,65}, {238,242,255,155}, {255,255,255,225} },
    // 4: Pure Blood Magma (Deep Obsidian & Scarlet)
    { {0,0,0,0}, {20,16,0,2}, {52,68,0,0}, {92,138,4,0}, {134,202,12,0}, {174,242,32,0}, {210,255,74,4}, {238,255,138,24}, {255,255,205,75} },
    // 5: Golden Maiar (Molten Sun Gold)
    { {0,0,0,0}, {20,22,12,0}, {52,85,45,0}, {92,162,96,0}, {134,225,155,4}, {174,255,202,18}, {210,255,235,78}, {238,255,250,168}, {255,255,255,240} }
};

static void updateFirePaletteBlend(uint8_t brightPct) {
    uint16_t blend256 = (uint16_t)constrain((int)roundf(s_palBlend * 256.0f), 0, 256);
    uint16_t mixKey = ((uint16_t)s_palFrom << 12) | ((uint16_t)s_palTo << 9) | blend256;
    if (mixKey == s_lastPalMixKey && brightPct == s_lastPalBright) return;
    s_lastPalMixKey = mixKey;
    s_lastPalBright = brightPct;

    uint32_t scale = ((uint32_t)brightPct * 256U) / 100U;
    uint32_t invB = 256U - blend256;
    const uint8_t* r0 = s_themeR[s_palFrom];
    const uint8_t* g0 = s_themeG[s_palFrom];
    const uint8_t* b0 = s_themeB[s_palFrom];
    const uint8_t* r1 = s_themeR[s_palTo];
    const uint8_t* g1 = s_themeG[s_palTo];
    const uint8_t* b1 = s_themeB[s_palTo];

    for (int i = 0; i < 256; ++i) {
        uint32_t rm = (r0[i] * invB + r1[i] * blend256) >> 8;
        uint32_t gm = (g0[i] * invB + g1[i] * blend256) >> 8;
        uint32_t bm = (b0[i] * invB + b1[i] * blend256) >> 8;
        uint8_t r = (uint8_t)((rm * scale) >> 8);
        uint8_t g = (uint8_t)((gm * scale) >> 8);
        uint8_t b = (uint8_t)((bm * scale) >> 8);
        s_firePal[i] = lgfx::swap565(r, g, b);
    }
}

static void updatePupilShapeBlend() {
    uint16_t blend256 = (uint16_t)constrain((int)roundf(s_pupBlend * 256.0f), 0, 256);
    uint16_t mixKey = ((uint16_t)s_pupFrom << 12) | ((uint16_t)s_pupTo << 9) | blend256;
    if (mixKey == s_lastPupMixKey) return;
    s_lastPupMixKey = mixKey;

    uint32_t invB = 256U - blend256;
    s_slitHalfH4 = (int32_t)((s_pupilHalfH4Presets[s_pupFrom] * invB + s_pupilHalfH4Presets[s_pupTo] * blend256) >> 8);
    const uint16_t* p0 = s_pupilPresets[s_pupFrom];
    const uint16_t* p1 = s_pupilPresets[s_pupTo];
    for (int qy = 0; qy < 288; ++qy) {
        s_slitShapeLut[qy] = (uint16_t)((p0[qy] * invB + p1[qy] * blend256) >> 8);
    }
}

void RadarView::initSauronTables() {
    // Precompute all 6 fire color themes once at boot for zero-cost smooth RGB morphing!
    for (int p = 0; p < 6; ++p) {
        const PalStop* st = PAL_THEMES[p];
        for (int s = 0; s < 8; ++s) {
            int i0 = st[s].idx, i1 = st[s + 1].idx;
            for (int i = i0; i <= i1; ++i) {
                float t = (float)(i - i0) / (float)max(1, i1 - i0);
                s_themeR[p][i] = (uint8_t)roundf(st[s].r + (st[s + 1].r - st[s].r) * t);
                s_themeG[p][i] = (uint8_t)roundf(st[s].g + (st[s + 1].g - st[s].g) * t);
                s_themeB[p][i] = (uint8_t)roundf(st[s].b + (st[s + 1].b - st[s].b) * t);
            }
        }
    }
    // Precompute all 4 pupil shape geometries once at boot (no soft-fp powf at runtime!)
    for (int pt = 0; pt < 4; ++pt) {
        int32_t hh4 = s_pupilHalfH4Presets[pt];
        for (int qy = 0; qy < 288; ++qy) {
            if (qy >= hh4) {
                s_pupilPresets[pt][qy] = 0;
            } else {
                float u = (float)qy / (float)hh4;
                float shape = 0.0f;
                switch (pt) {
                    case 0: shape = powf(1.0f - u * u, 1.25f); break;              // Cat-slit (Sauron)
                    case 1: shape = powf(1.0f - u, 1.15f) * 1.18f; break;          // Dragon diamond (Smaug)
                    case 2: shape = powf(1.0f - u * u, 0.85f) * 0.48f; break;      // Razor needle
                    case 3: shape = sqrtf(max(0.0f, 1.0f - u * u)) * 1.85f; break; // Demon oval / orb
                }
                s_pupilPresets[pt][qy] = (uint16_t)constrain((int)roundf(shape * 4096.0f), 0, 8192);
            }
        }
    }
    updateFirePaletteBlend(100);
    updatePupilShapeBlend();

    for (int i = 0; i < 2048; ++i) {
        int v = (int)roundf(sqrtf((float)(i * 8)));
        s_isqrtLut[i] = (uint8_t)min(v, 159);
    }

    // Precompute smoothstep-filtered seamless 128x128 two-band organic noise texture!
    uint8_t raw16[16 * 16];
    uint8_t raw32[32 * 32];
    for (int i = 0; i < 16 * 16; ++i) raw16[i] = (uint8_t)(fastRand() & 255U);
    for (int i = 0; i < 32 * 32; ++i) raw32[i] = (uint8_t)(fastRand() & 255U);

    for (int y = 0; y < 128; ++y) {
        // Octave A (16x16 smoothstepped -> 8px smooth billows)
        int gyA = y >> 3;
        float fyA = (y & 7) * (1.0f / 8.0f);
        float syA = fyA * fyA * (3.0f - 2.0f * fyA);
        int gyA1 = (gyA + 1) & 15;

        // Octave B (32x32 smoothstepped -> 4px crisp flame detail)
        int gyB = y >> 2;
        float fyB = (y & 3) * (1.0f / 4.0f);
        float syB = fyB * fyB * (3.0f - 2.0f * fyB);
        int gyB1 = (gyB + 1) & 31;

        for (int x = 0; x < 128; ++x) {
            int gxA = x >> 3;
            float fxA = (x & 7) * (1.0f / 8.0f);
            float sxA = fxA * fxA * (3.0f - 2.0f * fxA);
            int gxA1 = (gxA + 1) & 15;
            float a0 = raw16[gyA * 16 + gxA]  * (1.0f - sxA) + raw16[gyA * 16 + gxA1]  * sxA;
            float a1 = raw16[gyA1 * 16 + gxA] * (1.0f - sxA) + raw16[gyA1 * 16 + gxA1] * sxA;
            float vA = a0 * (1.0f - syA) + a1 * syA;

            int gxB = x >> 2;
            float fxB = (x & 3) * (1.0f / 4.0f);
            float sxB = fxB * fxB * (3.0f - 2.0f * fxB);
            int gxB1 = (gxB + 1) & 31;
            float b0 = raw32[gyB * 32 + gxB]  * (1.0f - sxB) + raw32[gyB * 32 + gxB1]  * sxB;
            float b1 = raw32[gyB1 * 32 + gxB] * (1.0f - sxB) + raw32[gyB1 * 32 + gxB1] * sxB;
            float vB = b0 * (1.0f - syB) + b1 * syB;

            int v = (int)roundf(vA * 0.65f + vB * 0.35f);
            s_smoothNoise[y * 128 + x] = (uint8_t)constrain(v, 0, 255);
        }
    }

    // Zero-division quadrant atan2 LUT (0..127 across 0..PI/2)
    for (int ay = 0; ay < 64; ++ay) {
        for (int ax = 0; ax < 64; ++ax) {
            if (ax == 0 && ay == 0) {
                s_octantAng[ay * 64 + ax] = 0;
            } else {
                float a = atan2f((float)ay, (float)ax) * (128.0f / 1.5707963f);
                s_octantAng[ay * 64 + ax] = (uint8_t)constrain((int)roundf(a), 0, 127);
            }
        }
    }

    // Precomputed radial base-heat LUT indexed by (warpedR + 48) in 0..255
    for (int i = 0; i < 256; ++i) {
        int wr = i - 48;
        int bh;
        if (wr < 26) {
            int cwr = (wr > 0) ? wr : 0;
            bh = 252 - ((cwr * 3) >> 1);
        } else if (wr < 74) {
            bh = 213 - ((wr - 26) * 125) / 48;
        } else {
            bh = max(12, 88 - (((wr - 74) * 18) >> 3));
        }
        s_baseHeatLut[i] = (uint8_t)constrain(bh, 0, 255);
    }

    for (int i = 0; i < 512; ++i) {
        float ang = i * (6.2831853f / 512.0f);
        float v = 0.42f * sinf(ang * 17.0f + 0.4f)
                + 0.33f * sinf(ang * 37.0f + 1.9f)
                + 0.25f * sinf(ang * 67.0f + 3.7f);
        s_fiberLut[i] = (int8_t)constrain((int)roundf(v * 30.0f), -64, 64);
    }

    // Precompute eyelid & cat-slit power curves ONCE at boot (ESP32-C3 has no FPU!)
    for (int x = 0; x < 240; ++x) {
        float u = (x - 120.0f) / 118.0f;
        float u2 = min(1.0f, u * u);
        s_lidCurveLut[x] = (uint16_t)roundf(powf(1.0f - u2, 0.65f) * 116.0f * 256.0f);
    }
}

void RadarView::prepareSauronFrame(const RadarConfig& cfg, uint8_t effBright, bool emberSleep) {
    uint32_t nowUs = micros();
    uint32_t nowMs = nowUs / 1000U;
    float dt = (s_lastFrameUs == 0) ? 0.024f : ((uint32_t)(nowUs - s_lastFrameUs) * 1e-6f);
    s_lastFrameUs = nowUs;
    if (dt < 0.004f) dt = 0.004f;
    if (dt > 0.075f) dt = 0.075f;

    float agilMul = constrain(cfg.agilityPct, (uint8_t)30, (uint8_t)200) * 0.01f;
    float invAgil = 1.0f / agilMul;

    // Smooth fire color theme transitions (fixed 0..5 or 6 = random cycling of all 6 colors!)
    if (s_alarmActive) {
        // Eye Alarm Strobe: rapid crimson-lava (4) <-> ice-blue siren (2) flash at 5 Hz!
        uint8_t strobePal = ((nowMs / 180U) & 1U) ? 4 : 2;
        s_palFrom  = strobePal;
        s_palTo    = strobePal;
        s_palBlend = 1.0f;
    } else if (cfg.sauronPalette < 6) {
        if (s_palTo != cfg.sauronPalette) {
            if (s_palBlend >= 0.99f) s_palFrom = s_palTo;
            s_palTo = cfg.sauronPalette;
            s_palBlend = 0.0f;
        }
    } else if (!emberSleep && (int32_t)(nowMs - s_nextRandPalMs) >= 0) {
        uint8_t nextP;
        do { nextP = (uint8_t)random(0, 6); } while (nextP == s_palTo);
        s_palFrom  = s_palTo;
        s_palTo    = nextP;
        s_palBlend = 0.0f;
        s_nextRandPalMs = nowMs + (uint32_t)(random(7500, 13500) * invAgil);
    }
    if (s_palBlend < 1.0f) {
        s_palBlend = min(1.0f, s_palBlend + dt * 0.70f); // ~1.4s silky RGB fire morph!
    }
    updateFirePaletteBlend(effBright);

    // Smooth pupil shape transitions (fixed 0..3 or 4 = random cycling of all 4 pupil geometries!)
    if (cfg.sauronPupil < 4) {
        if (s_pupTo != cfg.sauronPupil) {
            if (s_pupBlend >= 0.99f) s_pupFrom = s_pupTo;
            s_pupTo = cfg.sauronPupil;
            s_pupBlend = 0.0f;
        }
    } else if (!emberSleep && (int32_t)(nowMs - s_nextRandPupMs) >= 0) {
        uint8_t nextS;
        do { nextS = (uint8_t)random(0, 4); } while (nextS == s_pupTo);
        s_pupFrom  = s_pupTo;
        s_pupTo    = nextS;
        s_pupBlend = 0.0f;
        s_nextRandPupMs = nowMs + (uint32_t)(random(6500, 12000) * invAgil);
    }
    if (s_pupBlend < 1.0f) {
        s_pupBlend = min(1.0f, s_pupBlend + dt * 1.15f); // ~0.87s organic pupil morph!
    }
    updatePupilShapeBlend();

    // Night smoldering ember sleep mode: nearly closed eyelids, slow breathing embers
    if (emberSleep) {
        float t = nowUs * 1e-6f;
        float breath = 0.05f + 0.03f * sinf(t * 0.9f);
        s_lidTopCur += (breath - s_lidTopCur) * 0.25f;
        s_lidBotCur += (breath - s_lidBotCur) * 0.25f;
        s_gazePosX  *= 0.9f;
        s_gazePosY  *= 0.9f;
        s_flamePhase1   = fmodf(s_flamePhase1 + dt * 6.0f, 128.0f);
        s_flamePhase2   = fmodf(s_flamePhase2 + dt * 9.0f, 128.0f);
        s_flamePhaseRad = fmodf(s_flamePhaseRad + dt * 7.0f, 128.0f);
        s_eyeCenterX16  = 120 * 16;
        s_eyeCenterY16  = 120 * 16;
        s_slitTiltFp4   = 0;
        s_rageBoost     = 0;
        s_heatExtra     = -45;
        int32_t pulseW16 = 6 * 16;
        for (int qy = 0; qy < 288; ++qy) {
            s_slitHalfW16Lut[qy] = (int16_t)((pulseW16 * (int32_t)s_slitShapeLut[qy]) >> 12);
        }
        int32_t topScale = (int32_t)roundf(s_lidTopCur * 16.0f);
        int32_t botScale = (int32_t)roundf(s_lidBotCur * 16.0f);
        for (int x = 0; x < 240; ++x) {
            int32_t c = s_lidCurveLut[x];
            s_lidTop16[x] = (int16_t)(120 * 16 - ((c * topScale) >> 8));
            s_lidBot16[x] = (int16_t)(120 * 16 + ((c * botScale) >> 8));
        }
        return;
    }

    // Periodic FPS + stage timing telemetry on Serial
    ++s_fpsCounter;
    if (nowMs - s_fpsLastLogMs >= 3000UL) {
        float fps = s_fpsCounter * 1000.0f / (float)max<uint32_t>(1, nowMs - s_fpsLastLogMs);
        Serial.printf("[SAURON] %.1f FPS | cpu=%.1fms dmaWait=%.1fms | heap=%u\n",
                      fps,
                      (s_accCpuUs / 1000.0f) / max<uint32_t>(1, s_fpsCounter),
                      (s_accDmaUs / 1000.0f) / max<uint32_t>(1, s_fpsCounter),
                      ESP.getFreeHeap());
        s_fpsCounter = 0;
        s_accCpuUs = 0;
        s_accDmaUs = 0;
        s_fpsLastLogMs = nowMs;
    }

    bool manualActive = s_holdGaze || ((int32_t)(s_manualUntilMs - nowMs) > 0);

    // Expire finished cinematic sequence
    if (s_activeAction != 0 && (int32_t)(nowMs - s_actionEndMs) >= 0) {
        s_activeAction = 0;
    }

    // Autonomous Cinema Director: automatically alternates ALL 5 expressions & ALL 8 movie choreographies!
    if (!manualActive && s_autoDirector && s_activeAction == 0 && (int32_t)(nowMs - s_nextDirectorMs) >= 0) {
        int pick;
        do {
            pick = random(0, 13); // 0..4 = all 5 base expressions, 5..12 = all 8 cinematic movements!
        } while (pick == s_lastAutoScene);
        s_lastAutoScene = pick;

        if (pick < 5) {
            s_expression = pick; // 0..4
            s_nextDirectorMs = nowMs + (uint32_t)(random(6500, 11500) * invAgil);
        } else {
            s_expression = 0;
            startCinematicAction(pick - 4, nowMs); // 1..8
            s_nextDirectorMs = s_actionEndMs + (uint32_t)(random(5500, 10500) * invAgil);
        }
    }

    int expr = s_expression;
    int act  = s_activeAction;
    float tgtTop = 1.00f, tgtBot = 1.00f;
    float tgtBrowTilt = 0.0f; // Asymmetric dragon V-brow (-1..+1)
    float tgtSlitTilt = 0.0f; // Reptile slit angle
    float pupilWMod   = 0.0f; // Extra pupil dilation (+) or razor constriction (-)
    float stiff = manualActive ? 190.0f : 95.0f;
    float damp  = manualActive ? 26.0f  : 18.5f;
    s_rageBoost = 0;
    s_heatExtra = 0;

    if (s_alarmActive) {
        // Terrifying Eye Alarm visuals: dead-center lock, violent tremor, razor needle pupil, blinding flare!
        float el = nowUs * 1e-6f;
        stiff = 380.0f; damp = 18.0f;
        s_gazeTargetX = sinf(el * 38.0f) * 4.5f;
        s_gazeTargetY = cosf(el * 31.0f) * 3.0f;
        tgtTop = 1.08f; tgtBot = 1.08f;
        tgtBrowTilt = sinf(el * 22.0f) * 0.65f;
        pupilWMod = -6.2f;
        s_rageBoost = 1;
        s_heatExtra = ((nowMs / 180U) & 1U) ? 38 : 22;
    } else if (manualActive) {
        s_gazeTargetX = s_manualX;
        s_gazeTargetY = s_manualY;
        tgtBrowTilt   = constrain(s_manualX * 0.018f, -0.7f, 0.7f);
        tgtSlitTilt   = constrain(s_manualX * 0.008f, -0.35f, 0.35f);
    } else if (act != 0) {
        float el = (nowMs - s_actionStartMs) * 0.001f;
        switch (act) {
            case 1: { // 1: "I SEE YOU!" — Ring Sense & Razor Lock-On (5.2s)
                if (el < 0.85f) {
                    // Nervous high-speed twitching left/right sensing the One Ring!
                    stiff = 260.0f; damp = 20.0f;
                    s_gazeTargetX = sinf(el * 26.0f) * 28.0f;
                    s_gazeTargetY = cosf(el * 19.0f) * 10.0f;
                    tgtTop = 0.85f; tgtBot = 0.85f;
                    pupilWMod = 2.5f;
                } else if (el < 1.55f) {
                    // SNAP dead-center in wide shock, razor-thin 2px slit, blinding white flare!
                    stiff = 320.0f; damp = 24.0f;
                    s_gazeTargetX = 0.0f; s_gazeTargetY = 0.0f;
                    tgtTop = 1.06f; tgtBot = 1.06f;
                    pupilWMod = -5.6f;
                    s_rageBoost = 1; s_heatExtra = 26;
                } else {
                    // Menacing slow predatory squint right into viewer's soul!
                    s_gazeTargetX = sinf(el * 9.0f) * 1.2f;
                    s_gazeTargetY = 0.0f;
                    tgtTop = 0.58f; tgtBot = 0.70f;
                    pupilWMod = -5.2f;
                    s_rageBoost = 1; s_heatExtra = 16;
                }
                break;
            }
            case 2: { // 2: Barad-dur Searchlight Sweep across Mordor (8.5s)
                stiff = 55.0f; damp = 15.0f;
                if (el < 3.4f) {
                    s_gazeTargetX = -36.0f + (el / 3.4f) * 72.0f;
                    s_gazeTargetY = 5.0f + sinf(el * 2.0f) * 4.0f;
                    tgtTop = 0.82f; tgtBot = 0.88f;
                } else if (el < 5.0f) {
                    // Sudden halt & suspicious snap-back — spotted movement in Gorgoroth!
                    stiff = 220.0f; damp = 22.0f;
                    s_gazeTargetX = 14.0f; s_gazeTargetY = 6.0f;
                    tgtTop = 0.52f; tgtBot = 0.62f;
                    tgtBrowTilt = 0.55f; pupilWMod = -3.2f;
                } else {
                    s_gazeTargetX = 34.0f - ((el - 5.0f) / 3.5f) * 68.0f;
                    s_gazeTargetY = -3.0f;
                    tgtTop = 0.84f; tgtBot = 0.88f;
                }
                tgtSlitTilt = constrain(s_gazePosX * 0.009f, -0.4f, 0.4f);
                break;
            }
            case 3: { // 3: Reptile Double-Take + Double-Blink + Slanted Brow (4.0s)
                if (el < 0.9f) {
                    // Looking away bored
                    s_gazeTargetX = -28.0f; s_gazeTargetY = 9.0f;
                    tgtTop = 0.62f; tgtBot = 0.72f;
                } else if (el < 1.5f) {
                    // Wait... WHAT WAS THAT?! Snap right + trigger double-blink!
                    stiff = 290.0f; damp = 22.0f;
                    if (s_secondBlinkMs == 0) {
                        s_nextBlinkMs   = nowMs;
                        s_secondBlinkMs = nowMs + 250UL;
                    }
                    s_gazeTargetX = 24.0f; s_gazeTargetY = -4.0f;
                    tgtTop = 1.04f; tgtBot = 1.02f;
                    pupilWMod = 3.2f;
                } else {
                    // Deep suspicious side-glare with dramatic slanted eyebrow!
                    s_gazeTargetX = 22.0f; s_gazeTargetY = -3.0f;
                    tgtTop = 0.58f; tgtBot = 0.78f;
                    tgtBrowTilt = 0.85f; tgtSlitTilt = 0.30f;
                    pupilWMod = -3.0f;
                }
                if (el > 3.7f) s_secondBlinkMs = 0;
                break;
            }
            case 4: { // 4: Hypnotic Heartbeat of the One Ring (6.8s)
                s_gazeTargetX = 0.0f; s_gazeTargetY = 0.0f;
                // Lub-DUB cardiac double-pulse every 1.15s!
                float cyc = fmodf(el, 1.15f);
                float beat = expf(-powf((cyc - 0.14f) * 14.0f, 2.0f)) * 0.65f
                           + expf(-powf((cyc - 0.36f) * 11.0f, 2.0f)) * 1.00f;
                tgtTop = 0.88f + beat * 0.14f;
                tgtBot = 0.88f + beat * 0.14f;
                pupilWMod = beat * 5.8f - 2.2f;
                s_heatExtra = (int16_t)(beat * 34.0f - 8.0f);
                break;
            }
            case 5: { // 5: Mount Doom Eruption / Fall of Barad-dur (6.2s)
                if (el < 3.8f) {
                    // Violent panicked spinning & convulsing pupil!
                    stiff = 280.0f; damp = 16.0f;
                    s_gazeTargetX = cosf(el * 9.5f) * 34.0f;
                    s_gazeTargetY = sinf(el * 12.0f) * 18.0f;
                    tgtTop = 0.96f + 0.10f * sinf(el * 18.0f);
                    tgtBot = 0.96f;
                    tgtBrowTilt = sinf(el * 11.0f) * 0.9f;
                    tgtSlitTilt = cosf(el * 8.5f) * 0.55f;
                    pupilWMod = sinf(el * 20.0f) * 4.8f;
                    s_rageBoost = 1; s_heatExtra = 24;
                } else if (el < 5.2f) {
                    // Collapsing into dark smoldering embers...
                    s_gazeTargetX = 0.0f; s_gazeTargetY = 12.0f;
                    tgtTop = 0.14f; tgtBot = 0.22f;
                    pupilWMod = -4.0f; s_heatExtra = -42;
                } else {
                    // Awakening back from the shadows!
                    s_gazeTargetX = 0.0f; s_gazeTargetY = 0.0f;
                    tgtTop = 0.95f; tgtBot = 0.95f;
                }
                break;
            }
            case 6: { // 6: Menacing Dragon Roll & Asymmetric Scowl (5.4s)
                stiff = 70.0f; damp = 16.0f;
                float a = (el / 5.4f) * 6.2831853f;
                s_gazeTargetX = sinf(a) * 32.0f;
                s_gazeTargetY = -fabsf(cosf(a)) * 12.0f + 3.0f;
                tgtTop = 0.60f; tgtBot = 0.90f;
                tgtBrowTilt = sinf(a) * 0.95f;
                tgtSlitTilt = sinf(a) * 0.42f;
                pupilWMod = -2.6f; s_rageBoost = 1;
                break;
            }
            case 7: { // 7: Hypnosis of the Palantir (6.0s) — swirling slit tilt & deep breathing waves!
                s_gazeTargetX = sinf(el * 2.1f) * 8.0f;
                s_gazeTargetY = cosf(el * 2.1f) * 5.0f;
                tgtTop = 0.94f + 0.08f * sinf(el * 4.2f);
                tgtBot = 0.94f + 0.08f * sinf(el * 4.2f);
                tgtSlitTilt = sinf(el * 3.14f) * 0.75f;
                tgtBrowTilt = cosf(el * 3.14f) * 0.45f;
                pupilWMod   = sinf(el * 5.5f) * 4.5f;
                s_heatExtra = (int16_t)(16.0f * sinf(el * 5.5f));
                break;
            }
            case 8: { // 8: Berserk Predator Frenzy (4.2s) — rapid violent snaps + white-hot flare!
                stiff = 360.0f; damp = 20.0f;
                int slot = ((int)(el * 4.0f)) % 6;
                static const int8_t BX[6] = { -34,  32, -22,  35, -30,   0 };
                static const int8_t BY[6] = {  -8,  10,  12, -10,   4,   0 };
                s_gazeTargetX = (float)BX[slot];
                s_gazeTargetY = (float)BY[slot];
                tgtTop = 1.06f; tgtBot = 1.04f;
                tgtBrowTilt = (BX[slot] >= 0 ? 0.85f : -0.85f);
                pupilWMod = -4.5f;
                s_rageBoost = 1; s_heatExtra = 28;
                break;
            }
        }
    } else {
        // Standard autonomous searching + expression styling
        if (nowMs >= s_nextGazeMs) {
            uint32_t waitMin = (uint32_t)(((expr == 2) ? 500 : ((expr == 4) ? 2000 : 1100)) * invAgil);
            uint32_t waitMax = (uint32_t)(((expr == 2) ? 1300 : ((expr == 4) ? 4200 : 2900)) * invAgil);
            s_nextGazeMs = nowMs + (uint32_t)random(max<uint32_t>(220, waitMin), max<uint32_t>(450, waitMax));
            if (random(0, 100) < 30) {
                s_gazeTargetX = (float)random(-4, 5);
                s_gazeTargetY = (float)random(-3, 4);
            } else {
                s_gazeTargetX = (float)random(-32, 33);
                s_gazeTargetY = (float)random(-14, 15);
            }
        }
        switch (expr) {
            case 0: tgtTop = 1.00f; tgtBot = 1.00f; tgtBrowTilt = s_gazeTargetX * 0.012f; break;
            case 1: tgtTop = 0.56f; tgtBot = 0.64f; tgtBrowTilt = s_gazeTargetX * 0.020f; pupilWMod = -1.5f; break;
            case 2: tgtTop = 1.02f; tgtBot = 1.02f; s_rageBoost = 1; break;
            case 3: tgtTop = 0.62f; tgtBot = 0.94f; tgtBrowTilt = (s_gazeTargetX >= 0 ? 0.72f : -0.72f); s_rageBoost = 1; break;
            case 4: tgtTop = 0.36f; tgtBot = 0.48f; pupilWMod = 1.8f; s_heatExtra = -18; break;
        }
        tgtSlitTilt = constrain(s_gazePosX * 0.008f, -0.35f, 0.35f);
    }

    if (s_forceBlink) {
        s_forceBlink = false;
        s_nextBlinkMs = nowMs;
    }
    if (s_secondBlinkMs != 0 && (int32_t)(nowMs - s_secondBlinkMs) >= 0) {
        s_nextBlinkMs = s_secondBlinkMs;
        s_secondBlinkMs = 0;
    }
    float blinkMul = 1.0f;
    if (nowMs >= s_nextBlinkMs) {
        uint32_t dtB = nowMs - s_nextBlinkMs;
        if (dtB < 210) {
            float phase = (float)dtB * (6.2831853f / 210.0f);
            blinkMul = 0.52f + 0.48f * cosf(phase);
        } else {
            s_nextBlinkMs = nowMs + (uint32_t)random(6800, 14000);
        }
    }

    // Critically-damped spring-damper eye & brow kinematics
    if (!manualActive && act == 0) {
        stiff *= agilMul;
        damp  *= sqrtf(agilMul);
    }
    s_gazeVelX += ((s_gazeTargetX - s_gazePosX) * stiff - s_gazeVelX * damp) * dt;
    s_gazeVelY += ((s_gazeTargetY - s_gazePosY) * stiff - s_gazeVelY * damp) * dt;
    s_gazePosX += s_gazeVelX * dt;
    s_gazePosY += s_gazeVelY * dt;

    s_lidTopVel += ((tgtTop - s_lidTopCur) * 85.0f - s_lidTopVel * 17.5f) * dt;
    s_lidBotVel += ((tgtBot - s_lidBotCur) * 85.0f - s_lidBotVel * 17.5f) * dt;
    s_lidTopCur += s_lidTopVel * dt;
    s_lidBotCur += s_lidBotVel * dt;

    s_browTiltCur += (tgtBrowTilt - s_browTiltCur) * min(1.0f, dt * 8.0f);
    s_slitTiltCur += (tgtSlitTilt - s_slitTiltCur) * min(1.0f, dt * 9.0f);
    s_slitTiltFp4  = (int32_t)roundf(s_slitTiltCur * 6.5f); // in 1/16 px per scanline!

    // Continuous analog subpixel flame scroll phases
    float userFlameMul = constrain(cfg.flameSpeedPct, (uint8_t)30, (uint8_t)220) * 0.01f;
    float ldProxMul = 1.0f;
    if (!s_alarmActive && s_ldConnected && s_ldPresent && cfg.ldReact) {
        if (s_ldDistCm > 0 && s_ldDistCm < 90) {
            ldProxMul = 1.48f;
            s_rageBoost = 1;
            s_heatExtra = (int16_t)max<int>(s_heatExtra, 18);
            if (!manualActive && act == 0) {
                s_gazeTargetX *= 0.25f; // Lock gaze forward when viewer steps very close!
                s_gazeTargetY *= 0.25f;
                pupilWMod = min(pupilWMod, -3.5f);
            }
        } else if (s_ldDistCm >= 90 && s_ldDistCm < 240) {
            ldProxMul = 1.15f + (240.0f - s_ldDistCm) * (0.25f / 150.0f);
        }
        if (s_ldMoving && s_ldMoveEnergy >= 72) {
            ldProxMul = max(ldProxMul, 1.55f);
            s_rageBoost = 1;
            s_heatExtra = (int16_t)max<int>(s_heatExtra, 22);
        }
    }
    float speedMul = (s_alarmActive ? 2.15f : (s_rageBoost ? 1.50f : 1.0f)) * userFlameMul * ldProxMul;
    s_flamePhase1   = fmodf(s_flamePhase1   + dt * 26.0f * speedMul, 128.0f);
    s_flamePhase2   = fmodf(s_flamePhase2   + dt * 44.0f * speedMul, 128.0f);
    s_flamePhaseRad = fmodf(s_flamePhaseRad + dt * 34.0f * speedMul, 128.0f);

    float t = nowUs * 1e-6f;
    float driftX = sinf(t * 1.4f) * 1.1f + sinf(t * 17.0f) * (s_rageBoost ? 0.9f : 0.22f);
    float driftY = cosf(t * 1.1f) * 0.7f;

    s_eyeCenterX16 = (int32_t)roundf((120.0f + s_gazePosX + driftX) * 16.0f);
    s_eyeCenterY16 = (int32_t)roundf((120.0f + s_gazePosY + driftY) * 16.0f);

    float effTop = constrain(s_lidTopCur * blinkMul, 0.02f, 1.08f);
    float effBot = constrain(s_lidBotCur * blinkMul, 0.02f, 1.08f);

    // Pure-integer per-frame LUT scaling with dynamic pupil dilation/constriction & user pupilScalePct!
    float gxNorm = fabsf(s_gazePosX) * (1.0f / 92.0f);
    float foreshort = max(0.58f, 1.0f - gxNorm * gxNorm * 1.15f);
    float pupMul = constrain(cfg.pupilScalePct, (uint8_t)50, (uint8_t)180) * 0.01f;
    float rawW = constrain((8.4f + 1.05f * sinf(t * 3.2f) - s_rageBoost * 2.2f + pupilWMod) * pupMul, 1.6f, 22.0f);
    int32_t pulseW16 = (int32_t)roundf(rawW * foreshort * 16.0f);
    for (int qy = 0; qy < 288; ++qy) {
        s_slitHalfW16Lut[qy] = (int16_t)((pulseW16 * (int32_t)s_slitShapeLut[qy]) >> 12);
    }

    int32_t closeY16  = (int32_t)roundf((120.0f + s_gazePosY * 0.45f) * 16.0f);
    int32_t topScale  = (int32_t)roundf(effTop * 16.0f);
    int32_t botScale  = (int32_t)roundf(effBot * 16.0f);
    int32_t browSlope = (int32_t)roundf(s_browTiltCur * 4.8f); // asymmetric dragon brow tilt!
    for (int x = 0; x < 240; ++x) {
        int32_t c = s_lidCurveLut[x];
        int32_t tiltOff16 = (x - 120) * browSlope;
        s_lidTop16[x] = (int16_t)(closeY16 - ((c * topScale) >> 8) + tiltOff16);
        s_lidBot16[x] = (int16_t)(closeY16 + ((c * botScale) >> 8) + (tiltOff16 >> 2));
    }
}

// Sub-texel vertically-interpolated lookup into 128x128 smooth noise (2 loads, silky temporal glide!)
static inline int32_t __attribute__((always_inline)) sampleSmooth128(uint32_t ux, uint32_t vyFp4) {
    uint32_t y0 = (vyFp4 >> 4) & 127U;
    uint32_t yf = vyFp4 & 15U;
    uint32_t y1 = (y0 + 1U) & 127U;
    uint32_t xm = ux & 127U;
    uint32_t v0 = s_smoothNoise[(y0 << 7) | xm];
    uint32_t v1 = s_smoothNoise[(y1 << 7) | xm];
    return (int32_t)((v0 * (16U - yf) + v1 * yf) >> 4);
}

// Zero-division 512-step full-circle angle via 4KB quadrant LUT
static inline uint16_t __attribute__((always_inline)) fastLutAngle512(int32_t dx, int32_t dy) {
    uint32_t ax = (uint32_t)((dx < 0 ? -dx : dx) >> 1);
    uint32_t ay = (uint32_t)((dy < 0 ? -dy : dy) >> 1);
    if (ax > 63U) ax = 63U;
    if (ay > 63U) ay = 63U;
    uint32_t q = s_octantAng[(ay << 6) | ax]; // 0..127
    uint32_t ang;
    if (dx >= 0 && dy >= 0)      ang = q;
    else if (dx < 0 && dy >= 0)  ang = 255U - q;
    else if (dx < 0 && dy < 0)   ang = 256U + q;
    else                         ang = 511U - q;
    return (uint16_t)(ang & 511U);
}

// Helper: evaluate smooth fire heat at coarse grid point (gx*4, y) — zero stack spills!
static inline void __attribute__((always_inline)) evalFlameGridRow(
    int32_t y, int32_t ex, int32_t ey, int32_t slitKeepY, int32_t rageAdd,
    uint32_t ph1Fp4, uint32_t ph2Fp4, uint32_t phRadFp4,
    int32_t gxMin, int32_t gxMax, int16_t* outHeat, uint8_t* outN2) {

    int32_t dy = y - ey;
    int32_t ady = dy < 0 ? -dy : dy;
    int32_t dyScaled180 = (dy * 180) >> 8;
    int32_t dySq170 = (dy * dy * 170) >> 8;
    int32_t dyTip = (ady > slitKeepY) ? (ady - slitKeepY) : 0;
    int32_t dyTipSq = (dyTip * dyTip * 6) >> 2;
    uint32_t v1Fp4 = (uint32_t)((y << 4) - (dy << 2)) + ph1Fp4;
    uint32_t v2Fp4 = (uint32_t)(y << 5) + ph2Fp4;

    for (int32_t gx = gxMin; gx <= gxMax; ++gx) {
        int32_t px = gx << 2;
        int32_t dx = px - ex;
        uint16_t ang = fastLutAngle512(dx, dyScaled180);
        uint32_t rEyeIdx = (uint32_t)(dx * dx + dySq170) >> 3;
        int32_t rEye = s_isqrtLut[rEyeIdx < 2048U ? rEyeIdx : 2047U];

        int32_t n1   = sampleSmooth128((uint32_t)(px - (dx >> 3)), v1Fp4);
        int32_t n2   = sampleSmooth128((uint32_t)((px << 1) + 31), v2Fp4);
        int32_t nRad = sampleSmooth128((uint32_t)((ang >> 2) + (rEye >> 2)), (uint32_t)(rEye * 24) + phRadFp4);
        int32_t fbm  = (n1 * 3 + n2 * 2 + nRad * 3) >> 3;

        uint32_t dSlitIdx = (uint32_t)(dx * dx + dyTipSq) >> 3;
        int32_t distSlit = s_isqrtLut[dSlitIdx < 2048U ? dSlitIdx : 2047U];
        int32_t fiber = s_fiberLut[(ang + (rEye >> 1)) & 511];
        int32_t warpedIdx = distSlit + 48 - (((fbm - 128) * 32) >> 7) - ((fiber * 12) >> 6);
        if (warpedIdx < 0)   warpedIdx = 0;
        if (warpedIdx > 255) warpedIdx = 255;

        int32_t boilAmt = (distSlit < 8) ? 8 : ((distSlit > 64) ? 64 : distSlit);
        outHeat[gx] = (int16_t)((int32_t)s_baseHeatLut[warpedIdx] + (((fbm - 120) * boilAmt) >> 7) + rageAdd);
        outN2[gx]   = (uint8_t)n2;
    }
}

void IRAM_ATTR __attribute__((optimize("O3"))) RadarView::drawSauronStrip(int16_t y0, uint16_t* buf) {
    if (!buf) return;

    const int32_t ex16 = s_eyeCenterX16;
    const int32_t ey16 = s_eyeCenterY16;
    const int32_t ex = ex16 >> 4;
    const int32_t ey = ey16 >> 4;
    const int32_t slitH16 = s_slitHalfH4 << 2;
    const int32_t slitKeepY = (slitH16 * 3) >> 6;
    const uint32_t ph1Fp4   = (uint32_t)(s_flamePhase1 * 16.0f);
    const uint32_t ph2Fp4   = (uint32_t)(s_flamePhase2 * 16.0f);
    const uint32_t phRadFp4 = (uint32_t)((128.0f - s_flamePhaseRad) * 16.0f);
    const int32_t rageAdd   = s_rageBoost * 18 + s_heatExtra;
    const int32_t slitTilt  = s_slitTiltFp4;

    // Coarse 4x2 bilinear flame grid rows (61 samples wide) — keeps all inner-loop vars in registers!
    int16_t gHeatA[62], gHeatB[62];
    uint8_t gN2A[62],   gN2B[62];
    int16_t* topG = gHeatA;
    int16_t* botG = gHeatB;
    uint8_t* topN = gN2A;
    uint8_t* botN = gN2B;

    evalFlameGridRow(y0, ex, ey, slitKeepY, rageAdd, ph1Fp4, ph2Fp4, phRadFp4, 0, 60, topG, topN);

    for (int16_t row = 0; row < STRIP_H; row += 2) {
        int32_t yNext = y0 + row + 2;
        evalFlameGridRow(yNext, ex, ey, slitKeepY, rageAdd, ph1Fp4, ph2Fp4, phRadFp4, 0, 60, botG, botN);

        for (int32_t subY = 0; subY < 2; ++subY) {
            int32_t y = y0 + row + subY;
            int32_t y16 = y << 4;
            uint16_t* line = buf + (size_t)(row + subY) * SCREEN_W;
            int32_t cy2 = (y - CY) * (y - CY);
            if (cy2 > 119 * 119) {
                memset(line, 0, SCREEN_W * sizeof(uint16_t));
                continue;
            }

            uint32_t chordIdx = (uint32_t)(119 * 119 - cy2) >> 3;
            int32_t halfChord = s_isqrtLut[chordIdx < 2048U ? chordIdx : 2047U] + 1;
            int32_t xStart = max<int32_t>(0, (CX - halfChord) & ~3);
            int32_t xEnd   = min<int32_t>(SCREEN_W, (CX + halfChord + 4) & ~3);
            for (int32_t x = 0; x < xStart; ++x) line[x] = 0x0000;
            for (int32_t x = xEnd; x < SCREEN_W; ++x) line[x] = 0x0000;

            int32_t dy16 = y16 - ey16;
            int32_t ady16 = dy16 < 0 ? -dy16 : dy16;
            bool inSlitY = (ady16 < slitH16);
            int32_t curW16 = inSlitY ? s_slitHalfW16Lut[ady16 >> 2] : 0;
            int32_t rowEx16 = ex16 + (y - ey) * slitTilt;
            int32_t slitMinX = (rowEx16 >> 4) - 20;
            int32_t slitMaxX = (rowEx16 >> 4) + 20;

            // Inner circle chord where cx2 <= 94*94 (no rim vignette needed inside [xInnerL..xInnerR]!)
            int32_t innerR2 = 94 * 94 - cy2;
            int32_t innerHalf = (innerR2 > 0) ? s_isqrtLut[(uint32_t)innerR2 >> 3] : -1;
            int32_t xInnerL = CX - innerHalf;
            int32_t xInnerR = CX + innerHalf;

            for (int32_t x = xStart; x < xEnd; x += 4) {
                int32_t gx = x >> 2;
                int32_t h0, h1, n0, n1;
                if (subY == 0) {
                    h0 = topG[gx];     h1 = topG[gx + 1];
                    n0 = topN[gx];     n1 = topN[gx + 1];
                } else {
                    h0 = (topG[gx] + botG[gx]) >> 1;
                    h1 = (topG[gx + 1] + botG[gx + 1]) >> 1;
                    n0 = (topN[gx] + botN[gx]) >> 1;
                    n1 = (topN[gx + 1] + botN[gx + 1]) >> 1;
                }
                int32_t hStepFp2 = h1 - h0; // in 1/4ths across 4 pixels!
                int32_t hAccFp2  = h0 << 2;
                int32_t locWarp16 = ((((n0 + n1) >> 1) - 128) * 9) >> 7;

                for (int32_t k = 0; k < 4; ++k, hAccFp2 += hStepFp2) {
                    int32_t px = x + k;
                    int32_t dxScr = px - CX;
                    int32_t cx2 = dxScr * dxScr + cy2;
                    if (cx2 > 119 * 119) {
                        line[px] = 0x0000;
                        continue;
                    }

                    int32_t top16 = s_lidTop16[px];
                    int32_t bot16 = s_lidBot16[px];
                    if (y16 < top16 - 16 || y16 > bot16 + 16) {
                        int32_t dLidPx = ((y16 < top16) ? (top16 - y16) : (y16 - bot16)) >> 4;
                        int32_t ember = 68 - dLidPx * 9;
                        line[px] = (ember > 0) ? s_firePal[ember] : 0x0000;
                        continue;
                    }

                    int32_t heat = hAccFp2 >> 2;
                    int32_t pupilAlpha = 256;

                    if (inSlitY && px >= slitMinX && px <= slitMaxX) {
                        int32_t dx16 = (px << 4) - rowEx16;
                        int32_t adx16 = dx16 < 0 ? -dx16 : dx16;
                        int32_t dSlit16 = adx16 - curW16 + locWarp16;
                        if (dSlit16 <= -12) {
                            line[px] = 0x0000;
                            continue;
                        }
                        if (dSlit16 < 12) {
                            pupilAlpha = ((dSlit16 + 12) * 85) >> 3;
                        }
                    }

                    int32_t dTop16 = y16 - top16;
                    int32_t dBot16 = bot16 - y16;
                    int32_t dLid16 = (dTop16 < dBot16) ? dTop16 : dBot16;
                    if (dLid16 < 160) {
                        if (dLid16 <= 0) {
                            int32_t lidAlpha = 16 + dLid16;
                            int32_t innerH = (heat - 100 > 64) ? (heat - 100) : 64;
                            heat = (64 * (16 - lidAlpha) + innerH * lidAlpha) >> 4;
                        } else {
                            heat -= ((160 - dLid16) * 10) >> 4;
                        }
                    }

                    if (px < xInnerL || px > xInnerR) {
                        uint32_t rScrIdx = (uint32_t)cx2 >> 3;
                        int32_t rScr = s_isqrtLut[rScrIdx < 2048U ? rScrIdx : 2047U];
                        int32_t rimAtten = 256 - (rScr - 94) * 10;
                        if (rimAtten < 0) rimAtten = 0;
                        heat = (heat * rimAtten) >> 8;
                    }

                    if (pupilAlpha < 256) {
                        heat = (heat * pupilAlpha) >> 8;
                    }

                    if (heat < 0)   heat = 0;
                    if (heat > 255) heat = 255;
                    line[px] = s_firePal[heat];
                }
            }
        }

        // Swap bottom grid row into top grid row for next 2-scanline band (reuses evaluation!)
        int16_t* tmpG = topG; topG = botG; botG = tmpG;
        uint8_t* tmpN = topN; topN = botN; botN = tmpN;
    }
}
