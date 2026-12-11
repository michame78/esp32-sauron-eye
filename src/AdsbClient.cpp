#include "AdsbClient.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <math.h>

static constexpr double DEG_TO_RAD_D = 0.017453292519943295;
static constexpr double EARTH_R_KM   = 6371.0;

const char* bearingCardinalCz(float deg) {
    static const char* DIRS[8] = { "S", "SV", "V", "JV", "J", "JZ", "Z", "SZ" };
    while (deg < 0.0f) deg += 360.0f;
    int idx = (int)floorf((deg + 22.5f) / 45.0f) & 7;
    return DIRS[idx];
}

static void projectLocalKm(double homeLat, double homeLon, double lat, double lon,
                           float& dxKm, float& dyKm, float& distKm, float& bearingDeg) {
    double dLat = (lat - homeLat) * DEG_TO_RAD_D;
    double dLon = (lon - homeLon) * DEG_TO_RAD_D;
    double cosLat = cos(homeLat * DEG_TO_RAD_D);
    dxKm = (float)(dLon * cosLat * EARTH_R_KM);
    dyKm = (float)(dLat * EARTH_R_KM);
    distKm = sqrtf(dxKm * dxKm + dyKm * dyKm);
    float ang = atan2f(dxKm, dyKm) * 57.2957795f;
    if (ang < 0.0f) ang += 360.0f;
    bearingDeg = ang;
}

bool fetchAdsb(double homeLat, double homeLon, float rangeKm, AdsbState& state) {
    if (WiFi.status() != WL_CONNECTED) {
        snprintf(state.lastError, sizeof(state.lastError), "WiFi odpojeno");
        return false;
    }

    int distNm = (int)ceilf(rangeKm / 1.852f) + 2;
    if (distNm < 5) distNm = 5;
    if (distNm > 250) distNm = 250;

    char url[128];
    snprintf(url, sizeof(url),
             "https://opendata.adsb.fi/api/v3/lat/%.5f/lon/%.5f/dist/%d",
             homeLat, homeLon, distNm);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(7);

    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(7000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, url)) {
        snprintf(state.lastError, sizeof(state.lastError), "http.begin selhalo");
        state.lastHttp = -1;
        return false;
    }

    http.addHeader("Accept", "application/json");
    http.addHeader("User-Agent", "PlaneRadarC3/2.0");

    int code = http.GET();
    state.lastHttp = code;

    if (code != HTTP_CODE_OK) {
        snprintf(state.lastError, sizeof(state.lastError), "HTTP %d", code);
        http.end();
        return false;
    }

    JsonDocument filter;
    JsonObject acFilter   = filter["ac"].add<JsonObject>();
    acFilter["hex"]       = true;
    acFilter["flight"]    = true;
    acFilter["t"]         = true;
    acFilter["r"]         = true;
    acFilter["lat"]       = true;
    acFilter["lon"]       = true;
    acFilter["alt_baro"]  = true;
    acFilter["baro_rate"] = true;
    acFilter["gs"]        = true;
    acFilter["track"]     = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(),
                                               DeserializationOption::Filter(filter));
    http.end();

    if (err) {
        snprintf(state.lastError, sizeof(state.lastError), "JSON: %s", err.c_str());
        return false;
    }

    JsonArray arr = doc["ac"].as<JsonArray>();
    state.totalInApi = arr.size();
    state.count = 0;

    for (JsonObject obj : arr) {
        if (obj["lat"].isNull() || obj["lon"].isNull()) continue;

        double lat = obj["lat"].as<double>();
        double lon = obj["lon"].as<double>();
        float dx, dy, dist, brg;
        projectLocalKm(homeLat, homeLon, lat, lon, dx, dy, dist, brg);
        if (dist > rangeKm) continue;

        if (state.count >= MAX_AIRCRAFT) break;

        Aircraft& ac = state.list[state.count++];
        memset(&ac, 0, sizeof(ac));

        const char* hex = obj["hex"] | "";
        strncpy(ac.hex, hex, sizeof(ac.hex) - 1);

        const char* flt = obj["flight"] | "";
        size_t len = 0;
        for (size_t i = 0; i < sizeof(ac.callsign) - 1 && flt[i]; ++i) {
            if (flt[i] != ' ') ac.callsign[len++] = flt[i];
        }
        if (len == 0) {
            strncpy(ac.callsign, ac.hex, sizeof(ac.callsign) - 1);
            for (size_t i = 0; ac.callsign[i]; ++i) ac.callsign[i] = toupper(ac.callsign[i]);
        }

        const char* typ = obj["t"] | "";
        strncpy(ac.type, typ, sizeof(ac.type) - 1);

        const char* reg = obj["r"] | "";
        strncpy(ac.reg, reg, sizeof(ac.reg) - 1);

        ac.lat        = lat;
        ac.lon        = lon;
        ac.dxKm       = dx;
        ac.dyKm       = dy;
        ac.distKm     = dist;
        ac.bearingDeg = brg;

        if (obj["alt_baro"].is<const char*>()) {
            const char* s = obj["alt_baro"].as<const char*>();
            ac.onGround = (strcmp(s, "ground") == 0);
            ac.altFt = 0;
        } else {
            ac.onGround = false;
            ac.altFt = obj["alt_baro"] | 0;
        }

        ac.vertRateFpm = (int16_t)(obj["baro_rate"] | 0);
        ac.speedKt     = (int16_t)roundf(obj["gs"] | 0.0f);
        ac.trackDeg    = obj["track"] | 0.0f;
    }

    // Sort closest aircraft first
    for (size_t i = 1; i < state.count; ++i) {
        Aircraft key = state.list[i];
        size_t j = i;
        while (j > 0 && state.list[j - 1].distKm > key.distKm) {
            state.list[j] = state.list[j - 1];
            --j;
        }
        state.list[j] = key;
    }

    state.lastOkMs = millis();
    state.lastError[0] = '\0';
    return true;
}
