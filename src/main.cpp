#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <time.h>

#include "AdsbClient.h"
#include "Config.h"
#include "DisplayConfig.h"
#include "LD2410Client.h"
#include "RadarView.h"
#include "WeatherClient.h"
#include "WebPortal.h"

static LGFX_C3_Round     tft;
static RadarView         radarView;
static RadarConfig       radarCfg;
static AdsbState         adsbState;
static WeatherState      weatherState;
static LD2410Client      ld2410;
static WebPortal         webPortal;
static SemaphoreHandle_t dataMutex = nullptr;

// Staging buffers owned exclusively by netWorkerTask
static AdsbState         stagingAdsb;
static WeatherState      stagingWeather;

static volatile bool     forceNetPoll   = true;
static volatile bool     forceRender    = true;
static volatile bool     otaInProgress  = false;

static uint32_t          lastRenderMs   = 0;
static uint32_t          lastCycleMs    = 0;
static uint32_t          lastWifiChkMs  = 0;
static float             radarSweepDeg  = 0.0f;

static uint8_t nextEnabledMode(uint8_t currentMode, uint8_t mask) {
    if (mask == 0) mask = 0x1F;
    for (uint8_t step = 1; step <= MODE_COUNT; ++step) {
        uint8_t cand = (currentMode + step) % MODE_COUNT;
        if (mask & (1U << cand)) return cand;
    }
    return currentMode;
}

static void onConfigChanged() {
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    uint8_t rot = radarCfg.rotation;
    xSemaphoreGive(dataMutex);

    radarView.setRotation(rot);
    lastCycleMs = millis();
    forceRender = true;
}

static void onForceRefresh() {
    forceNetPoll = true;
}

static void onOtaStatus(const char* msg) {
    otaInProgress = true;
    radarView.drawStatusScreen("WEB OTA", msg, "Nevypinejte napajeni", 0xFEA0);
}

// Background network worker so TLS handshakes never freeze the clock or web UI!
static void netWorkerTask(void* param) {
    uint32_t lastAdsbMs    = 0;
    uint32_t lastWeatherMs = 0;

    for (;;) {
        if (otaInProgress) {
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        uint32_t now = millis();
        xSemaphoreTake(dataMutex, portMAX_DELAY);
        double   lat        = radarCfg.lat;
        double   lon        = radarCfg.lon;
        float    rangeKm    = radarCfg.rangeKm;
        uint16_t refreshS   = radarCfg.refreshS;
        uint8_t  curMode    = radarCfg.mode;
        uint16_t autoCycleS = radarCfg.autoCycleS;
        xSemaphoreGive(dataMutex);

        bool doAll = forceNetPoll;
        if (doAll) forceNetPoll = false;

#if CONFIG_FREERTOS_UNICORE
        // On single-core ESP32-C3, pause heavy mbedTLS handshakes while dedicated Eye of Sauron mode is active!
        // On dual-core ESP32-S3, netWorker runs on Core 0 so Core 1 renders 45+ FPS uninterrupted.
        if (!doAll && curMode == MODE_SAURON && autoCycleS == 0) {
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }
#else
        (void)curMode;
        (void)autoCycleS;
#endif

        // 1. Weather poll (on boot, force refresh, or every 10 minutes)
        if (doAll || lastWeatherMs == 0 || (now - lastWeatherMs >= 600000UL)) {
            if (WiFi.status() == WL_CONNECTED) {
                lastWeatherMs = now;
                bool wok = fetchWeather(lat, lon, stagingWeather);
                Serial.printf("[NET] Weather: %s (%.1f C)\n",
                              wok ? "OK" : stagingWeather.lastError, stagingWeather.tempC);
                xSemaphoreTake(dataMutex, portMAX_DELAY);
                weatherState = stagingWeather;
                xSemaphoreGive(dataMutex);
                forceRender = true;
            }
        }

        // 2. ADS-B poll
        if (doAll || lastAdsbMs == 0 || (now - lastAdsbMs >= (uint32_t)refreshS * 1000UL)) {
            if (WiFi.status() == WL_CONNECTED) {
                lastAdsbMs = millis();
                bool ok = fetchAdsb(lat, lon, rangeKm, stagingAdsb);
                Serial.printf("[NET] ADS-B: %s (%u AC, heap=%u)\n",
                              ok ? "OK" : stagingAdsb.lastError,
                              (unsigned)stagingAdsb.count, ESP.getFreeHeap());
                xSemaphoreTake(dataMutex, portMAX_DELAY);
                adsbState = stagingAdsb;
                xSemaphoreGive(dataMutex);
                forceRender = true;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

void setup() {
    Serial.begin(115200);
    delay(350);
    Serial.printf("\n=== %s Smart Hub v2 ===\n", ESP.getChipModel());

    dataMutex = xSemaphoreCreateMutex();
    loadRadarConfig(radarCfg);

    // One-time default switch into Eye of Sauron mode upon upgrade
    {
        Preferences p;
        if (p.begin("radar", false)) {
            if (!p.getBool("sauronV1", false)) {
                p.putBool("sauronV1", true);
                radarCfg.mode = MODE_SAURON;
                radarCfg.autoCycleS = 0;
                p.putUChar("mode", radarCfg.mode);
                p.putUShort("cycleS", radarCfg.autoCycleS);
            }
            p.end();
        }
    }

    if (!radarView.init(tft)) {
        Serial.println("Display/sprite init failed!");
    }
    radarView.setRotation(radarCfg.rotation);

    // Immediate 2-second fiery Sauron wakeup splash so hardware/display is verified instantly at boot!
    {
        RadarConfig bootSnap = radarCfg;
        bootSnap.mode = MODE_SAURON;
        uint32_t tSplash = millis();
        while (millis() - tSplash < 2200UL) {
            radarView.renderFrame(bootSnap, adsbState, weatherState, nullptr, 0.0f);
            delay(1);
        }
    }

    // Always configure Central European Timezone (works both via NTP and offline browser sync!)
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    bool wifiOk = false;
    bool hasSavedCustom = (radarCfg.wifiSsid[0] != '\0');
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); // Keep radio awake so ARP & HTTP requests never time out!
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    WiFi.setTxPower(WIFI_POWER_15dBm);
#endif
    WiFi.persistent(true);
    WiFi.setAutoReconnect(true);

    String targetSsid = hasSavedCustom ? String(radarCfg.wifiSsid) : WiFi.SSID();
    Serial.printf("[WIFI] Target SSID='%s' (custom=%d)\n", targetSsid.c_str(), hasSavedCustom ? 1 : 0);
    if (targetSsid.length() > 0) {
        char sub[36];
        snprintf(sub, sizeof(sub), "WiFi: %s", targetSsid.c_str());
        radarView.drawStatusScreen("PRIPOJUJI...", sub, "Cekam na router", 0x07FF);

        if (hasSavedCustom) {
            WiFi.begin(radarCfg.wifiSsid, radarCfg.wifiPass);
        } else {
            WiFi.begin();
        }
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - t0 < 15000UL)) {
            delay(150);
        }
        wifiOk = (WiFi.status() == WL_CONNECTED);
        if (!wifiOk) {
            Serial.printf("[WIFI] Connect failed, status=%d\n", (int)WiFi.status());
        }
    }

    if (wifiOk) {
        Serial.printf("WiFi OK: %s  IP: %s  Free heap: %u\n",
                      WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), ESP.getFreeHeap());
        if (MDNS.begin("plane-radar")) {
            Serial.println("mDNS: http://plane-radar.local");
        }
        configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");

        char ipBuf[32];
        snprintf(ipBuf, sizeof(ipBuf), "IP: %s", WiFi.localIP().toString().c_str());
        radarView.drawStatusScreen("WIFI OK", ipBuf, "http://plane-radar.local", 0x3F29);
        delay(2200);
    } else {
        // Portable AP_STA hotspot (AP_STA allows scanning nearby home Wi-Fi directly from 192.168.4.1!)
        WiFi.disconnect(false);
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP("Sauron-Eye");
        Serial.printf("Hotspot mode: SSID=Sauron-Eye IP=%s\n", WiFi.softAPIP().toString().c_str());
        radarView.drawStatusScreen("HOTSPOT AP", "WiFi: Sauron-Eye", "http://192.168.4.1", 0xFD20);
        delay(1600);
    }

    ld2410.begin();
    webPortal.setLD2410(&ld2410.state());
    webPortal.begin(radarCfg, adsbState, weatherState, dataMutex,
                    onConfigChanged, onForceRefresh, onOtaStatus);

    if (wifiOk) {
#if CONFIG_FREERTOS_UNICORE
        xTaskCreate(netWorkerTask, "netWorker", 10240, nullptr, 1, nullptr);
#else
        xTaskCreatePinnedToCore(netWorkerTask, "netWorker", 10240, nullptr, 1, nullptr, 0);
#endif
    }

    lastCycleMs = millis();
}

void loop() {
    webPortal.handleClient();
    if (otaInProgress) {
        delay(5);
        return;
    }

    uint32_t now = millis();

    // Periodic WiFi reconnect guard (only in configured pure STA mode, not while hosting Sauron-Eye AP)
    if (now - lastWifiChkMs >= 15000UL) {
        lastWifiChkMs = now;
        if (WiFi.getMode() == WIFI_STA && WiFi.status() != WL_CONNECTED) {
            Serial.println("[WIFI] Reconnecting...");
            WiFi.reconnect();
        }
    }

    // Snapshot config & state quickly under mutex
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    if (radarCfg.autoCycleS > 0 && (now - lastCycleMs >= (uint32_t)radarCfg.autoCycleS * 1000UL)) {
        lastCycleMs = now;
        radarCfg.mode = nextEnabledMode(radarCfg.mode, radarCfg.cycleMask);
        forceRender = true;
    }
    RadarConfig cfgSnap = radarCfg;
    xSemaphoreGive(dataMutex);

    // Fast 1-Hz non-blocking clock cache (zero impact on 30+ FPS Sauron rendering!)
    static uint32_t  lastClockMs  = 0;
    static struct tm cachedTm     = {};
    static bool      hasValidTime = false;
    if (hasValidTime == false || (now - lastClockMs >= 1000UL)) {
        lastClockMs = now;
        time_t ep = time(nullptr);
        hasValidTime = (ep > 1700000000L);
        if (hasValidTime) {
            localtime_r(&ep, &cachedTm);
        }
    }

    // Non-blocking 24 GHz mmWave radar polling (< 30 us) & Eye Alarm / Presence update
    ld2410.poll();
    RadarView::sauronUpdateRadar(cfgSnap, ld2410.state(), hasValidTime ? &cachedTm : nullptr);

    int sleepOvr = 0;
    bool sleeping = RadarView::isCurrentlySleeping(cfgSnap, hasValidTime ? &cachedTm : nullptr, sleepOvr);

    // Frame pacing: idle during Night Sleep, unlocked ~32 FPS in Sauron mode, ~8 FPS in Radar sweep
    uint32_t frameIntervalMs = 1000UL;
    if (sleeping) {
        frameIntervalMs = (cfgSnap.sleepStyle == 0) ? 500UL : 180UL;
    } else if (cfgSnap.mode == MODE_SAURON) {
        frameIntervalMs = 0UL;
    } else if (cfgSnap.mode == MODE_RADAR && cfgSnap.radarSweep) {
        frameIntervalMs = 125UL;
    }

    if (forceRender || (now - lastRenderMs >= frameIntervalMs)) {
        uint32_t dt = now - lastRenderMs;
        lastRenderMs = now;
        forceRender = false;

        if (!sleeping && cfgSnap.mode == MODE_RADAR && cfgSnap.radarSweep) {
            radarSweepDeg += (dt * 0.045f); // ~45 deg/sec smooth radar rotation
            if (radarSweepDeg >= 360.0f) radarSweepDeg -= 360.0f;
        }

        // Copy shared state under mutex so rendering never blocks network or vice versa
        static AdsbState    adsbSnap;
        static WeatherState wxSnap;
        if (!sleeping && cfgSnap.mode != MODE_SAURON) {
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            adsbSnap = adsbState;
            wxSnap   = weatherState;
            xSemaphoreGive(dataMutex);
        }

        radarView.renderFrame(cfgSnap, adsbSnap, wxSnap,
                              hasValidTime ? &cachedTm : nullptr, radarSweepDeg, sleeping);
    }

    if (sleeping) {
        delay(cfgSnap.sleepStyle == 0 ? 50 : 15);
    } else {
        delay(cfgSnap.mode == MODE_SAURON ? 1 : 8);
    }
}
