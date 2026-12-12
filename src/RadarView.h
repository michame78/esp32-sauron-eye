#pragma once

#include "AdsbClient.h"
#include "Config.h"
#include "DisplayConfig.h"
#include "LD2410Client.h"
#include "WeatherClient.h"

class RadarView {
public:
    bool init(LGFX_C3_Round& tft);
    void setRotation(uint8_t rot);

    void drawStatusScreen(const char* title, const char* line1, const char* line2,
                          uint16_t accentColor = 0x07FF);

    void renderFrame(const RadarConfig& cfg, const AdsbState& adsb,
                     const WeatherState& weather, const struct tm* tmNow,
                     float sweepDeg, bool sleeping = false);

    void renderBlackSleep();

    static void sauronControl(float normX, float normY, bool hasGaze, bool releaseGaze,
                              bool holdGaze, bool hasHold, bool triggerBlink, int expr);
    static void sauronAction(int actionId, int autoDirToggle);
    static void sauronSetSleepOverride(int ovr); // 0=Auto, 1=ForceSleep, 2=ForceAwake
    static void sauronUpdateRadar(const RadarConfig& cfg, const LD2410State& ld, const struct tm* tmNow);
    static void sauronTriggerAlarm(bool active, const struct tm* tmNow);
    static void sauronGetAlarmInfo(bool& outActive, uint32_t& outCount, const char*& outLastTime);
    static bool isCurrentlySleeping(const RadarConfig& cfg, const struct tm* tmNow, int& outOverride);
    static void sauronGetInfo(int& outExpr, int& outAction, bool& outAutoDir, const char*& outLabel,
                              uint8_t& outLivePal, uint8_t& outLivePup);

private:
    LGFX_C3_Round* _tft = nullptr;
    lgfx::LGFX_Sprite _strip;
    lgfx::LGFX_Sprite _stripB;
    bool _stripOk = false;
    bool _stripBOk = false;
    bool _blackPainted = false;

    static constexpr int16_t SCREEN_W = 240;
    static constexpr int16_t SCREEN_H = 240;
    static constexpr int16_t STRIP_H  = 40;
    static constexpr int16_t CX       = 120;
    static constexpr int16_t CY       = 120;
    static constexpr int16_t RADAR_R  = 102;

    void applyStripDimming(uint8_t brightnessPct);
    void drawWeatherIcon(int16_t x, int16_t y, int16_t r, int wmoCode, bool isDay);
    void drawJetSilhouette(int16_t px, int16_t py, float trackDeg, float scale, uint16_t col);

    void drawRadarStrip(int16_t y0, const RadarConfig& cfg,
                        const AdsbState& adsb, const struct tm* tmNow, float sweepDeg);
    void drawClockStrip(int16_t y0, const RadarConfig& cfg, const AdsbState& adsb,
                        const WeatherState& weather, const struct tm* tmNow);
    void drawFlightStrip(int16_t y0, const RadarConfig& cfg,
                         const AdsbState& adsb, const struct tm* tmNow);
    void drawWeatherStrip(int16_t y0, const WeatherState& weather, const struct tm* tmNow);
    void drawSystemStrip(int16_t y0, const AdsbState& adsb,
                         const WeatherState& weather, const struct tm* tmNow);
    void initSauronTables();
    void prepareSauronFrame(const RadarConfig& cfg, uint8_t effBright, bool emberSleep);
    void drawSauronStrip(int16_t y0, uint16_t* buf);
};
