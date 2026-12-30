#include <cassert>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../progress.h"

struct CardFile {
    std::string data;
    size_t pos = 0;
    size_t size() const { return data.size(); }
    bool seek(size_t offset) { pos = offset; return pos <= size(); }
    size_t read(uint8_t *p, size_t n) {
        if (n > size() - pos) return 0;
        memcpy(p, data.data() + pos, n);
        pos += n;
        return n;
    }
};

static void checkDeck(const char *path, unsigned count) {
    std::ifstream file(path, std::ios::binary);
    CardFile sd{std::string(std::istreambuf_iterator<char>(file), {})};
    Study study{};
    Deck &deck = study.deck;
    uint8_t frame[cardSize];
    assert(deck.open(sd, false));
    for (unsigned i=0; i<deck.count; ++i) assert(deck.read(sd, i, frame));
    assert(!deck.read(sd, deck.count, frame));
    sd.data.back() ^= 1;
    assert(!deck.read(sd, deck.count-1, frame));
    sd.data.back() ^= 1;
    sd.data[sizeof(DeckHeader)] ^= 1;
    assert(sd.seek(0) && !deck.open(sd, false));
    sd.data[sizeof(DeckHeader)] ^= 1;
    assert(sd.seek(0) && deck.open(sd, false));

    // Updated artwork changes frame checksums, but not the original review IDs.
    assert(deck.count == count);
    CardFile old{sd.data.substr(deck.offset, 60*cardSize)};
    Deck legacy{};
    assert(legacy.open(old, true));
    for (unsigned i=0; i<60; ++i) {
        assert(deck.entries[i].id == original[i].id);
        assert(legacy.read(old, i, frame) == (deck.entries[i].checksum == original[i].checksum));
    }

    LegacyState saved{};
    saved.current = 1;
    saved.marked = 1;
    saved.day = 6;
    saved.lastMorning = 20000;
    saved.due[0] = UINT32_MAX;
    saved.due[1] = 7;
    saved.stage[0] = 2;
    saved.status = NetworkStatus::Connected;
    saved.weather.day = saved.attempted = 20000;
    assert(study.migrate(saved) && study.validHistory());
    unsigned last = count - 1;
    std::swap(deck.entries[1], deck.entries[last]);
    assert(study.update(20000, NONE, false));
    Trainer &t = study.progress.trainer;
    assert(t.current == last && t.marked && t.due[last] == 7 && t.day == 6);
    assert(t.due[0] == UINT32_MAX && t.stage[0] == 2);
    assert(study.state.weather.day == 20000 && study.state.status == NetworkStatus::Connected);
    deck.count = 1;
    assert(study.update(20000, KNOWN, false) && t.current == NO_CARD);
    deck.count = count;
    assert(study.update(20000, NONE, false) && t.current == 1 && t.due[last] == 7);
    for (unsigned i=1; i<deck.count; ++i) {
        assert(t.current == i && study.update(20000, KNOWN, false));
    }
    assert(t.current == NO_CARD && study.validHistory() && study.state.reviews == count);
    assert(study.update(20001, NONE, false) && t.current == NO_CARD && t.day == 7);
    sd.data.pop_back();
    assert(sd.seek(0) && !deck.open(sd, false));
    printf("Original 60 and %u cards: migration, reorder, removal, completion and corruption OK\n", count);
}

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
    s.trainer.count = 60;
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

    if (argc == 3 && std::string(argv[1]) == "--deck") {
        checkDeck(argv[2], 3050);
    } else if (argc == 3 && std::string(argv[1]) == "--study-deck") {
        checkDeck(argv[2], 150);
    } else if (argc == 2) {
        std::ifstream file(argv[1]);
        std::string data((std::istreambuf_iterator<char>(file)), {});
        assert(parseForecast(data.data(), data.size(), calendarAt(time(nullptr)).day, forecast));
        for (auto slot : forecast.slots) printf("%d C  ", slot.degrees);
    }
    puts("Stockholm calendar, reviews, offline rollover and forecast: OK");
}
