#pragma once

#include <Arduino.h>

static constexpr size_t MAX_AIRCRAFT = 32;

struct Aircraft {
    char    hex[8];
    char    callsign[10];
    char    type[6];     // ICAO aircraft type e.g. B77L, A320, L410
    char    reg[10];     // Registration e.g. OK-HHA, D-AALB
    double  lat;
    double  lon;
    int32_t altFt;       // barometric altitude in feet
    int16_t vertRateFpm; // vertical rate in ft/min
    int16_t speedKt;     // ground speed in knots
    float   trackDeg;    // aircraft heading (0=N, 90=E)
    float   bearingDeg;  // bearing from home to aircraft (0=N, 90=E)
    float   distKm;      // distance from home
    float   dxKm;        // east offset in km
    float   dyKm;        // north offset in km
    bool    onGround;
};

struct AdsbState {
    Aircraft list[MAX_AIRCRAFT];
    size_t   count         = 0;
    size_t   totalInApi    = 0;
    uint32_t lastOkMs      = 0;
    int      lastHttp      = 0;
    bool     fetching      = false;
    char     lastError[48] = {0};
};

bool fetchAdsb(double homeLat, double homeLon, float rangeKm, AdsbState& state);
const char* bearingCardinalCz(float deg);
