#pragma once
#include <ArduinoJson.h>
#include <cmath>
#include <cstring>
#include <ctime>

enum class Sky : uint8_t { Sun, Moon, Cloud, Fog, Rain, Snow, Thunder };
struct Slot {
    int8_t degrees;
    Sky sky;
};
struct Forecast {
    uint32_t day;
    Slot slots[3];
};

static inline bool parseForecast(const char *body, size_t size, uint32_t day, Forecast &result) {
    JsonDocument doc;
    if (!day || deserializeJson(doc, body, size)) return false;
    JsonObjectConst hourly = doc["hourly"];
    JsonArrayConst times = hourly["time"], degrees = hourly["temperature_2m"], codes = hourly["weather_code"];
    JsonArrayConst daylight = hourly["is_day"];
    if (times.size() < 23 || times.size() > 25 ||
        times.size() != degrees.size() || times.size() != codes.size() || times.size() != daylight.size())
        return false;
    Forecast fresh{day, {}};
    time_t midnight = time_t(day) * 86400;
    tm date{};
    gmtime_r(&midnight, &date);
    for (int i=0; i<3; ++i) {
        char wanted[20];
        date.tm_hour = 8 + 6*i;
        strftime(wanted, sizeof wanted, "%Y-%m-%dT%H:00", &date);
        size_t j = 0;
        while (j < times.size() && times[j] != wanted) ++j;
        if (j == times.size() || !degrees[j].is<float>() || !codes[j].is<int>() ||
            !daylight[j].is<unsigned>() || daylight[j].as<unsigned>() > 1) return false;
        float t = degrees[j].as<float>();
        if (!std::isfinite(t) || t < -60 || t > 60) return false;
        Sky sky;
        switch (codes[j].as<int>()) {
            case 0: case 1: sky = daylight[j].as<int>() ? Sky::Sun : Sky::Moon; break;
            case 2: case 3: sky = Sky::Cloud; break;
            case 45: case 48: sky = Sky::Fog; break;
            case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 65:
            case 66: case 67: case 80: case 81: case 82: sky = Sky::Rain; break;
            case 71: case 73: case 75: case 77: case 85: case 86: sky = Sky::Snow; break;
            case 95: case 96: case 99: sky = Sky::Thunder; break;
            default: return false;
        }
        fresh.slots[i] = {static_cast<int8_t>(std::lround(t)), sky};
    }
    result = fresh;
    return true;
}
