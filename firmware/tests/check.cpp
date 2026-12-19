#include <cassert>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../daily.h"
#include "../forecast.h"

static time_t local(int month, int day, int hour) {
    tm t{};
    t.tm_year = 126;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_isdst = -1;
    return mktime(&t);
}

int main(int argc, char **argv) {
    setenv("TZ", stockholm, 1);
    tzset();
    auto spring = local(3, 28, 6), fall = local(10, 24, 6);
    assert(calendarAt(spring).next - spring == 23 * 3600);
    assert(calendarAt(fall).next - fall == 25 * 3600);
    auto day = calendarAt(spring).day;
    assert(calendarAt(spring - 1).day == day-1);
    Progress s{};
    schedule(&s.trainer);
    assert(!advance(s, day, NONE, false));
    assert(advance(s, day, DIFFICULT, false) && s.trainer.marked);
    Progress restored = s;
    assert(!advance(restored, day, NONE, false) && restored.trainer.marked);
    assert(advance(restored, day+1, NONE, false) && restored.trainer.current == 1);
    assert(!advance(restored, day+1, NONE, false));
    assert(advance(restored, day+2, NONE, false) && restored.trainer.current == 0);
    assert(advance(restored, day+4, KNOWN, false));
    assert(restored.trainer.day == 4 && restored.trainer.due[0] == UINT32_MAX);
    assert(advance(restored, 0, NONE, true));
    assert(!advance(restored, day+5, NONE, false));
    for (int i=1; i<60; ++i) assert(advance(restored, day+5, KNOWN, false));
    assert(restored.trainer.current == NO_CARD);

    JsonDocument doc;
    for (int h=0; h<24; ++h) {
        if (h == 2) continue; // No 02:00 on the spring DST change.
        char stamp[20];
        snprintf(stamp, sizeof stamp, "2026-03-29T%02d:00", h);
        doc["hourly"]["time"].add(std::string(stamp));
        doc["hourly"]["temperature_2m"].add(h-10.4);
        doc["hourly"]["is_day"].add(h < 18 ? 1 : 0);
        doc["hourly"]["weather_code"].add(h == 14 ? 71 : 0);
    }
    auto parse = [&](uint32_t target, Forecast &forecast) {
        std::string data;
        serializeJson(doc, data);
        return parseForecast(data.data(), data.size(), target, forecast);
    };
    Forecast forecast{};
    assert(parse(day+1, forecast));
    assert(forecast.slots[0].degrees == -2 && forecast.slots[0].sky == Sky::Sun);
    assert(forecast.slots[1].degrees == 4 && forecast.slots[1].sky == Sky::Snow);
    assert(forecast.slots[2].degrees == 10 && forecast.slots[2].sky == Sky::Moon);
    assert(!parse(day, forecast));
    doc["hourly"]["temperature_2m"][13] = nullptr;
    assert(!parse(day+1, forecast) && forecast.slots[1].degrees == 4);

    if (argc == 2) {
        std::ifstream file(argv[1]);
        std::string data((std::istreambuf_iterator<char>(file)), {});
        assert(parseForecast(data.data(), data.size(), calendarAt(time(nullptr)).day, forecast));
        for (auto slot : forecast.slots) printf("%d C  ", slot.degrees);
    }
    puts("Stockholm calendar, reviews, offline rollover and forecast: OK");
}
