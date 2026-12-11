#include "WeatherClient.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

// Clean ASCII text for built-in display fonts
const char* weatherCodeText(int wmoCode) {
    if (wmoCode == 0) return "JASNO";
    if (wmoCode == 1) return "SKORO JASNO";
    if (wmoCode == 2) return "POLOJASNO";
    if (wmoCode == 3) return "ZATAZENO";
    if (wmoCode <= 48) return "MLHA";
    if (wmoCode <= 57) return "MRHOLENI";
    if (wmoCode <= 67) return "DEST";
    if (wmoCode <= 77) return "SNEZENI";
    if (wmoCode <= 82) return "PREHANKY";
    if (wmoCode <= 86) return "SNIH PREH.";
    return "BOURKA";
}

// Proper Czech UTF-8 text for the Web UI
const char* weatherCodeTextCzUtf8(int wmoCode) {
    if (wmoCode == 0) return "Jasno";
    if (wmoCode == 1) return "Skoro jasno";
    if (wmoCode == 2) return "Polojasno";
    if (wmoCode == 3) return "Zataženo";
    if (wmoCode <= 48) return "Mlha";
    if (wmoCode <= 57) return "Mrholení";
    if (wmoCode <= 67) return "Déšť";
    if (wmoCode <= 77) return "Sněžení";
    if (wmoCode <= 82) return "Přeháňky";
    if (wmoCode <= 86) return "Sněhové přeháňky";
    return "Bouřka";
}

bool fetchWeather(double lat, double lon, WeatherState& state) {
    if (WiFi.status() != WL_CONNECTED) {
        snprintf(state.lastError, sizeof(state.lastError), "WiFi odpojeno");
        return false;
    }

    char url[340];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,relative_humidity_2m,apparent_temperature,surface_pressure,wind_speed_10m,weather_code,is_day"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
             "&timezone=auto&forecast_days=3",
             lat, lon);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(7);

    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(7000);

    if (!http.begin(client, url)) {
        snprintf(state.lastError, sizeof(state.lastError), "http.begin selhalo");
        return false;
    }

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        snprintf(state.lastError, sizeof(state.lastError), "HTTP %d", code);
        http.end();
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream());
    http.end();

    if (err) {
        snprintf(state.lastError, sizeof(state.lastError), "JSON: %s", err.c_str());
        return false;
    }

    JsonObject cur = doc["current"];
    if (cur.isNull()) {
        snprintf(state.lastError, sizeof(state.lastError), "Chybi current");
        return false;
    }

    state.tempC       = cur["temperature_2m"] | 0.0f;
    state.feelsLikeC  = cur["apparent_temperature"] | state.tempC;
    state.pressureHpa = cur["surface_pressure"] | 1013.0f;
    state.humidityPct = cur["relative_humidity_2m"] | 0;
    state.windKmh     = cur["wind_speed_10m"] | 0.0f;
    state.wmoCode     = cur["weather_code"] | 0;
    state.isDay       = (cur["is_day"] | 1) != 0;

    JsonObject daily = doc["daily"];
    for (int i = 0; i < 3; ++i) {
        if (!daily.isNull()) {
            state.days[i].tempMaxC   = daily["temperature_2m_max"][i] | state.tempC;
            state.days[i].tempMinC   = daily["temperature_2m_min"][i] | state.tempC;
            state.days[i].wmoCode    = daily["weather_code"][i] | state.wmoCode;
            state.days[i].precipProb = daily["precipitation_probability_max"][i] | 0;
        } else {
            state.days[i].tempMaxC   = state.tempC;
            state.days[i].tempMinC   = state.tempC;
            state.days[i].wmoCode    = state.wmoCode;
            state.days[i].precipProb = 0;
        }
    }

    state.valid = true;
    state.lastOkMs = millis();
    state.lastError[0] = '\0';
    return true;
}
