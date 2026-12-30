#include <cassert>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../src/progress.h"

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

struct SavedPreferences {
    std::string blob;
    uint8_t choice = RANDOM;
    bool isKey(const char *key) { return std::string(key) == "studyV2" && !blob.empty(); }
    size_t getBytesLength(const char *) { return blob.size(); }
    size_t getBytes(const char *, void *out, size_t n) {
        if (blob.size() != n) return 0;
        memcpy(out, blob.data(), n);
        return n;
    }
    uint8_t getUChar(const char *, uint8_t) { return choice; }
    size_t putUChar(const char *, uint8_t value) { choice = value; return 1; }
};

static void checkGroups() {
    Study study{};
    auto &deck = study.deck;
    deck.count = 6;
    Entry entries[6];
    for (unsigned i=0; i<6; ++i) {
        deck.entries[i].id = i + 1;
        entries[i] = {i + 1, i / 2};
    }
    DeckHeader h{{'S','V','L','1'}, 6, checksum(entries, sizeof entries)};
    CardFile levels{std::string(reinterpret_cast<char *>(&h), sizeof h) +
                    std::string(reinterpret_cast<char *>(entries), sizeof entries)};
    assert(deck.openLevels(levels));
    bool seen[2]{};
    for (uint32_t seed=1; seed<=40; ++seed) {
        Study fresh{};
        fresh.deck = deck;
        assert(fresh.update(20000, NONE, false, INTERMEDIATE, seed));
        unsigned i = fresh.progress.trainer.current;
        assert(i == 2 || i == 3);
        seen[i-2] = true;
        assert(fresh.update(20001, NONE, false, INTERMEDIATE, seed+1));
        assert(fresh.progress.trainer.current >= 2 && fresh.progress.trainer.current <= 3);
    }
    assert(seen[0] && seen[1]);
    study.state.day = 2;
    study.state.current = 1;
    study.state.marked = 1;
    assert(study.remember(1, 1, 0));
    assert(study.update(20000, NONE, false, INTERMEDIATE, 17, true));
    assert(study.find(1)->due == 1 && study.find(1)->stage == 0);
    assert(study.update(20000, KNOWN, false, INTERMEDIATE, 21));
    assert(study.update(20000, KNOWN, false, INTERMEDIATE, 30));
    assert(study.progress.trainer.current == NO_CARD && study.find(1)->due == 1);
    assert(study.update(20000, NONE, false, BEGINNER, 23, true));
    assert(study.state.current == 1 && study.state.marked && study.find(1)->stage == 0);
    assert(study.validHistory());
    Study single = study;
    single.deck.count = 1;
    assert(single.update(20000, NONE, false, BEGINNER, 25, true));
    assert(single.state.current == 1 && single.state.marked && single.find(1)->due == 1);
    Study morning = study;
    assert(morning.update(20002, NONE, false, ADVANCED, 29));
    assert(morning.state.day == 4 && morning.find(1)->due == 1);
    assert(morning.update(20002, NONE, false, BEGINNER, 30, true));
    assert(morning.state.current == 1 && morning.state.marked);

    SavedPreferences prefs;
    State before{};
    State old = study.state;
    old.marked = 1;
    prefs.blob.assign(reinterpret_cast<char *>(&old), sizeof old);
    Study restored{};
    restored.deck = deck;
    memcpy(restored.history, study.history, sizeof study.history);
    assert(loadChoice(prefs) == RANDOM && saveChoice(prefs, ADVANCED));
    assert(restoreState(prefs, restored, before, [](Study &s) { return s.validHistory(); }));
    assert(!memcmp(&old, &restored.state, sizeof old) && loadChoice(prefs) == ADVANCED);
    assert(restored.update(20000, NONE, false, ADVANCED, 27));
    assert(restored.progress.trainer.current >= 4 && restored.progress.trainer.current <= 5);
    assert(restored.find(1)->due == study.find(1)->due);
    prefs.blob.pop_back();
    assert(!restoreState(prefs, restored, before, [](Study &s) { return s.validHistory(); }));
    prefs.choice = 99;
    assert(loadChoice(prefs) == RANDOM);

    levels.seek(0);
    levels.data.back() ^= 1;
    assert(!deck.openLevels(levels) && deck.effectiveGroup(BEGINNER) == RANDOM);
    levels.data.clear();
    levels.seek(0);
    assert(!deck.openLevels(levels));
    study.deck.levelsReady = false;
    assert(study.update(20000, NONE, false, ADVANCED, 31, true));
    assert(study.progress.trainer.current < 6);
    entries[5].id = 100; // Valid checksum, but missing an ID from this deck.
    h.checksum = checksum(entries, sizeof entries);
    levels = {std::string(reinterpret_cast<char *>(&h), sizeof h) +
              std::string(reinterpret_cast<char *>(entries), sizeof entries)};
    assert(!deck.openLevels(levels));
    deck.levelsReady = true;
    memset(deck.groups, BEGINNER, 6);
    assert(deck.effectiveGroup(ADVANCED) == RANDOM);
    puts("Level index, group shuffle, waiting reviews, choice and studyV2 compatibility: OK");
}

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
    checkGroups();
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
