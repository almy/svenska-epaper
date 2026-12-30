#pragma once
#include <time.h>
#define DECK_COUNT 8192
#include "trainer.h"

constexpr char stockholm[] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
constexpr time_t firstValidTime = 1735689600; // 2025-01-01 UTC

struct Calendar {
    uint32_t day;
    time_t next;
};

static inline Calendar calendarAt(time_t now) {
    if (now < firstValidTime) return {0, now + 86400};
    tm local{};
    localtime_r(&now, &local);
    if (local.tm_hour < 6) --local.tm_mday;
    local.tm_sec = local.tm_min = 0;
    local.tm_hour = 6;
    local.tm_isdst = -1;
    // Stockholm 06:00 and its UTC equivalent always fall on the same civil date.
    auto day = static_cast<uint32_t>(mktime(&local) / 86400);
    ++local.tm_mday;
    local.tm_isdst = -1;
    return {day, mktime(&local)};
}

struct Progress {
    Trainer trainer;
    uint32_t lastMorning;
};

static inline bool advance(Progress &s, uint32_t today, Action action, bool offlineTimer) {
    bool morning = (today && s.lastMorning && today > s.lastMorning) || (!today && offlineTimer);
    if (today && today > s.lastMorning) {
        if (morning) s.trainer.day += today - s.lastMorning - 1;
        s.lastMorning = today;
    }
    if (!today && offlineTimer && s.lastMorning) ++s.lastMorning;
    // A simultaneous press applies to the visible card, never to a card the user hasn't seen.
    if (morning && (action != NONE || s.trainer.current == NO_CARD)) ++s.trainer.day;
    return apply(&s.trainer, morning && action == NONE ? MORNING : action);
}
