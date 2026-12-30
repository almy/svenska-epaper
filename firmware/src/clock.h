#pragma once
#include <Wire.h>
#include "daily.h"

// PCF85063 time and alarm registers are UTC. Register 03 marks clocks set by this app.
namespace boardClock {
constexpr uint8_t address = 0x51, marker = 0xb6;

static bool write(uint8_t reg, const uint8_t *data, size_t count) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(data, count);
    return Wire.endTransmission() == 0;
}

static uint8_t bcd(int n) { return (n / 10) * 16 + n % 10; }
static int number(int b) { return (b >> 4) * 10 + (b & 15); }

static bool save(time_t now) {
    tm t{};
    gmtime_r(&now, &t);
    uint8_t data[] = {marker, bcd(t.tm_sec), bcd(t.tm_min), bcd(t.tm_hour),
                      bcd(t.tm_mday), bcd(t.tm_wday), bcd(t.tm_mon+1), bcd(t.tm_year-100)};
    uint8_t control = 0;
    return write(0, &control, 1) && write(3, data, sizeof data);
}

static bool restore() {
    // Called before setting the local timezone.
    uint8_t off = 0;
    if (!write(1, &off, 1)) return false;
    Wire.beginTransmission(address);
    Wire.write(3);
    if (Wire.endTransmission(false) || Wire.requestFrom(address, size_t(8)) != 8) return false;
    uint8_t data[8];
    if (Wire.readBytes(data, sizeof data) != sizeof data || data[0] != marker || (data[1] & 0x80))
        return false;
    tm t{};
    t.tm_year = number(data[7]) + 100;
    t.tm_mon = number(data[6]) - 1;
    t.tm_mday = number(data[4]);
    t.tm_hour = number(data[3]);
    t.tm_min = number(data[2]);
    t.tm_sec = number(data[1]);
    timeval tv = {mktime(&t), 0};
    return tv.tv_sec >= firstValidTime && settimeofday(&tv, nullptr) == 0;
}

static bool alarm(time_t when) {
    tm t{};
    gmtime_r(&when, &t);
    uint8_t data[] = {0, bcd(t.tm_min), bcd(t.tm_hour), 0x80, 0x80};
    uint8_t enable = 0x80;
    return write(0x0b, data, sizeof data) && write(1, &enable, 1);
}
}
