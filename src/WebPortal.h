#pragma once

#include "AdsbClient.h"
#include "Config.h"
#include "WeatherClient.h"
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class WebPortal {
public:
    void begin(RadarConfig& cfg, AdsbState& adsb, WeatherState& weather,
               SemaphoreHandle_t mutex,
               void (*onConfigChanged)(), void (*onForceRefresh)(),
               void (*onOtaStatus)(const char* msg));
    void handleClient();

private:
    WebServer         _server{80};
    RadarConfig*      _cfg     = nullptr;
    AdsbState*        _adsb    = nullptr;
    WeatherState*     _weather = nullptr;
    SemaphoreHandle_t _mutex   = nullptr;

    void (*_onConfigChanged)()          = nullptr;
    void (*_onForceRefresh)()           = nullptr;
    void (*_onOtaStatus)(const char*)   = nullptr;

    void handleRoot();
    void handleStatus();
    void handleSaveConfig();
    void handleSetMode();
    void handleSetBrightness();
    void handleSauron();
    void handleSyncTime();
    void handleWifiScan();
    void handleWifiSave();
    void handleReboot();
    void handleOtaUpload();
    void handleOtaDone();
};
