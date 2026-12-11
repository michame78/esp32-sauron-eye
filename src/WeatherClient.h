#pragma once

#include <Arduino.h>

struct DailyForecast {
    float tempMinC   = 0.0f;
    float tempMaxC   = 0.0f;
    int   wmoCode    = 0;
    int   precipProb = 0;
};

struct WeatherState {
    bool          valid         = false;
    bool          isDay         = true;
    float         tempC         = 0.0f;
    float         feelsLikeC    = 0.0f;
    float         pressureHpa   = 1013.0f;
    int           humidityPct   = 0;
    float         windKmh       = 0.0f;
    int           wmoCode       = 0;
    DailyForecast days[3];
    uint32_t      lastOkMs      = 0;
    char          lastError[48] = {0};
};

bool fetchWeather(double lat, double lon, WeatherState& state);
const char* weatherCodeText(int wmoCode);
const char* weatherCodeTextCzUtf8(int wmoCode);
