#pragma once

#include <Arduino.h>
#include <Preferences.h>

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef DEFAULT_WIFI_SSID
#define DEFAULT_WIFI_SSID ""
#endif
#ifndef DEFAULT_WIFI_PASS
#define DEFAULT_WIFI_PASS ""
#endif
#ifndef DEFAULT_HOME_LAT
#define DEFAULT_HOME_LAT 50.087500 // Prague center default (configurable in Web UI)
#endif
#ifndef DEFAULT_HOME_LON
#define DEFAULT_HOME_LON 14.421400
#endif

enum DisplayMode : uint8_t {
    MODE_RADAR   = 0,
    MODE_CLOCK   = 1,
    MODE_FLIGHT  = 2,
    MODE_WEATHER = 3,
    MODE_SYSTEM  = 4,
    MODE_SAURON  = 5,
    MODE_COUNT   = 6
};

struct RadarConfig {
    double   lat           = DEFAULT_HOME_LAT;
    double   lon           = DEFAULT_HOME_LON;
    float    rangeKm       = 40.0f;     // Radar radius in km
    bool     useMiles      = false;
    bool     showRunways   = true;
    bool     radarSweep    = true;      // Rotating sweep line on radar
    bool     autoNightDim  = true;      // Auto dim 22:00 - 06:00
    uint8_t  brightnessPct = 100;       // 15..100 software RGB565 brightness
    uint16_t refreshS      = 10;        // ADS-B poll interval in seconds
    uint8_t  rotation      = 0;         // 0..3
    uint8_t  mode          = MODE_SAURON;
    uint16_t autoCycleS    = 0;         // 0 = off, >0 = cycle modes every N seconds
    uint8_t  cycleMask     = 0x0F;      // Bitmask of modes included in auto-cycle

    // Night Sleep Mode (default 22:00 -> 07:00)
    bool     sleepEnabled  = true;
    uint8_t  sleepStartH   = 22;        // 0..23
    uint8_t  sleepEndH     = 7;         // 0..23
    uint8_t  sleepStyle    = 0;         // 0 = pure black sleep, 1 = dim smoldering ember

    // Extended Eye of Sauron customization
    uint8_t  sauronPalette = 6;         // 0..5 color theme, 6 = random auto-cycle all 6 colors
    uint8_t  sauronPupil   = 4;         // 0..3 pupil geometry, 4 = random auto-cycle all 4 shapes
    uint8_t  flameSpeedPct = 100;       // 30..220 %
    uint8_t  pupilScalePct = 100;       // 50..180 %
    uint8_t  agilityPct    = 100;       // 30..200 %
    bool     sauronClock   = false;     // Subtle HH:MM overlay at bottom rim

    // HLK-LD2410B 24 GHz mmWave Radar Presence & Eye Alarm
    bool     ldReact       = true;      // Eye reacts dynamically to distance & motion
    bool     ldAutoSleep   = true;      // Auto-sleep when room empty, wake on presence
    uint16_t ldIdleS       = 120;       // Seconds of empty room before sleeping (15..1800)
    bool     ldAlarm       = false;     // "Eye Alarm" strobe & alert on motion detection
    uint16_t ldAlarmCm     = 180;       // Alarm trigger range in cm (30..500)
    uint8_t  ldHud         = 1;         // 0=off, 1=subtle ember dot + armed ruby dot, 2=bottom proximity arc

    // Built-in Wi-Fi credentials (empty = launches "Sauron-Eye" AP at 192.168.4.1 for easy Web setup)
    char     wifiSsid[33]  = DEFAULT_WIFI_SSID;
    char     wifiPass[65]  = DEFAULT_WIFI_PASS;
};

inline bool isInSleepWindow(const RadarConfig& cfg, int hour) {
    if (!cfg.sleepEnabled || hour < 0 || hour > 23) return false;
    if (cfg.sleepStartH == cfg.sleepEndH) return false;
    if (cfg.sleepStartH < cfg.sleepEndH) {
        return (hour >= cfg.sleepStartH && hour < cfg.sleepEndH);
    }
    return (hour >= cfg.sleepStartH || hour < cfg.sleepEndH);
}

inline void loadRadarConfig(RadarConfig& cfg) {
    Preferences prefs;
    if (prefs.begin("radar", true)) {
        cfg.lat           = prefs.getDouble("lat", cfg.lat);
        cfg.lon           = prefs.getDouble("lon", cfg.lon);
        cfg.rangeKm       = prefs.getFloat("rangeKm", cfg.rangeKm);
        cfg.useMiles      = prefs.getBool("miles", cfg.useMiles);
        cfg.showRunways   = prefs.getBool("runways", cfg.showRunways);
        cfg.radarSweep    = prefs.getBool("sweep", cfg.radarSweep);
        cfg.autoNightDim  = prefs.getBool("nightDim", cfg.autoNightDim);
        cfg.brightnessPct = constrain(prefs.getUChar("bright", cfg.brightnessPct), (uint8_t)15, (uint8_t)100);
        cfg.refreshS      = prefs.getUShort("refresh", cfg.refreshS);
        cfg.rotation      = prefs.getUChar("rot", cfg.rotation) & 3;
        cfg.mode          = prefs.getUChar("mode", cfg.mode) % MODE_COUNT;
        cfg.autoCycleS    = prefs.getUShort("cycleS", cfg.autoCycleS);
        cfg.cycleMask     = prefs.getUChar("cMask", cfg.cycleMask);
        if (cfg.cycleMask == 0) cfg.cycleMask = 0x3F;

        cfg.sleepEnabled  = prefs.getBool("slpEn", cfg.sleepEnabled);
        cfg.sleepStartH   = prefs.getUChar("slpSt", cfg.sleepStartH) % 24;
        cfg.sleepEndH     = prefs.getUChar("slpEnH", cfg.sleepEndH) % 24;
        cfg.sleepStyle    = prefs.getUChar("slpSty", cfg.sleepStyle) % 2;

        cfg.sauronPalette = prefs.getUChar("sPal", cfg.sauronPalette) % 7;
        cfg.sauronPupil   = prefs.getUChar("sPup", cfg.sauronPupil) % 5;
        cfg.flameSpeedPct = constrain(prefs.getUChar("sFlSpd", cfg.flameSpeedPct), (uint8_t)30, (uint8_t)220);
        cfg.pupilScalePct = constrain(prefs.getUChar("sPupSc", cfg.pupilScalePct), (uint8_t)50, (uint8_t)180);
        cfg.agilityPct    = constrain(prefs.getUChar("sAgil", cfg.agilityPct), (uint8_t)30, (uint8_t)200);
        cfg.sauronClock   = prefs.getBool("sClk", cfg.sauronClock);
        cfg.ldReact       = prefs.getBool("ldRct", cfg.ldReact);
        cfg.ldAutoSleep   = prefs.getBool("ldSlp", cfg.ldAutoSleep);
        cfg.ldIdleS       = constrain(prefs.getUShort("ldIdl", cfg.ldIdleS), (uint16_t)15, (uint16_t)1800);
        cfg.ldAlarm       = prefs.getBool("ldAlm", cfg.ldAlarm);
        cfg.ldAlarmCm     = constrain(prefs.getUShort("ldACm", cfg.ldAlarmCm), (uint16_t)30, (uint16_t)500);
        cfg.ldHud         = prefs.getUChar("ldHud", cfg.ldHud) % 3;
        String ss = prefs.getString("wSsid", cfg.wifiSsid);
        String pw = prefs.getString("wPass", cfg.wifiPass);
        if (ss.length() > 0) {
            strncpy(cfg.wifiSsid, ss.c_str(), sizeof(cfg.wifiSsid) - 1);
            cfg.wifiSsid[sizeof(cfg.wifiSsid) - 1] = '\0';
            strncpy(cfg.wifiPass, pw.c_str(), sizeof(cfg.wifiPass) - 1);
            cfg.wifiPass[sizeof(cfg.wifiPass) - 1] = '\0';
        }
        prefs.end();
    }
}

inline void saveRadarConfig(const RadarConfig& cfg) {
    Preferences prefs;
    if (prefs.begin("radar", false)) {
        prefs.putDouble("lat", cfg.lat);
        prefs.putDouble("lon", cfg.lon);
        prefs.putFloat("rangeKm", cfg.rangeKm);
        prefs.putBool("miles", cfg.useMiles);
        prefs.putBool("runways", cfg.showRunways);
        prefs.putBool("sweep", cfg.radarSweep);
        prefs.putBool("nightDim", cfg.autoNightDim);
        prefs.putUChar("bright", cfg.brightnessPct);
        prefs.putUShort("refresh", cfg.refreshS);
        prefs.putUChar("rot", cfg.rotation);
        prefs.putUChar("mode", cfg.mode);
        prefs.putUShort("cycleS", cfg.autoCycleS);
        prefs.putUChar("cMask", cfg.cycleMask);

        prefs.putBool("slpEn", cfg.sleepEnabled);
        prefs.putUChar("slpSt", cfg.sleepStartH);
        prefs.putUChar("slpEnH", cfg.sleepEndH);
        prefs.putUChar("slpSty", cfg.sleepStyle);

        prefs.putUChar("sPal", cfg.sauronPalette);
        prefs.putUChar("sPup", cfg.sauronPupil);
        prefs.putUChar("sFlSpd", cfg.flameSpeedPct);
        prefs.putUChar("sPupSc", cfg.pupilScalePct);
        prefs.putUChar("sAgil", cfg.agilityPct);
        prefs.putBool("sClk", cfg.sauronClock);
        prefs.putBool("ldRct", cfg.ldReact);
        prefs.putBool("ldSlp", cfg.ldAutoSleep);
        prefs.putUShort("ldIdl", cfg.ldIdleS);
        prefs.putBool("ldAlm", cfg.ldAlarm);
        prefs.putUShort("ldACm", cfg.ldAlarmCm);
        prefs.putUChar("ldHud", cfg.ldHud);
        prefs.putString("wSsid", cfg.wifiSsid);
        prefs.putString("wPass", cfg.wifiPass);
        prefs.end();
    }
}
