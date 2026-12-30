#pragma once
#include "deck.h"
#include "forecast.h"
#include "pairing.h"

// Exact NVS "study60" layout from cb09f75. Leave this key intact on upgrade.
struct LegacyState {
    uint32_t day, due[60];
    uint8_t stage[60], current, marked;
    uint32_t lastMorning;
    Forecast weather;
    uint32_t attempted;
    NetworkStatus status;
};
static_assert(sizeof(LegacyState) == 332 && offsetof(LegacyState, lastMorning) == 308);

struct State {
    uint32_t day, lastMorning, current;
    uint32_t reviews, crc, attempted;
    Forecast weather;
    NetworkStatus status;
    uint8_t marked, slot, upgraded;
};
static_assert(sizeof(State) == 40, "Keep the studyV2 NVS layout unchanged");

template<class Preferences>
LevelGroup loadChoice(Preferences &prefs) {
    uint8_t choice = prefs.getUChar("level", RANDOM);
    return choice <= RANDOM ? static_cast<LevelGroup>(choice) : RANDOM;
}

template<class Preferences>
bool saveChoice(Preferences &prefs, LevelGroup choice) {
    return choice <= RANDOM && prefs.putUChar("level", choice) == 1;
}

struct Review {
    uint32_t id, due, stage;
};

// Store only seen words, keyed by ID rather than position. Keep temporarily
// removed words so switching between the small and full decks is reversible.
struct Study {
    Deck deck;
    Progress progress;
    Review history[COUNT];
    State state;

    Review *find(uint32_t id) {
        return std::lower_bound(history, history + state.reviews, id,
            [](const Review &r, uint32_t key) { return r.id < key; });
    }

    bool remember(uint32_t id, uint32_t due, uint32_t stage) {
        Review *r = find(id);
        Review *end = history + state.reviews;
        if (r == end || r->id != id) {
            if (state.reviews == COUNT) return false;
            std::move_backward(r, end, end + 1);
            ++state.reviews;
        }
        *r = {id, due, stage};
        return true;
    }

    bool migrate(const LegacyState &old) {
        if (old.current > 60 || old.marked > 1) return false;
        state.day = old.day;
        state.lastMorning = old.lastMorning;
        state.current = old.current == 60 ? 0 : original[old.current].id;
        state.marked = old.marked;
        state.weather = old.weather;
        state.attempted = old.attempted;
        state.status = old.status;
        for (unsigned i=0; i<60; ++i) {
            if (old.stage[i] > 3) return false;
            if (old.due[i] && !remember(original[i].id, old.due[i], old.stage[i])) return false;
        }
        return true;
    }

    bool validHistory() const {
        if (state.reviews > COUNT || state.marked > 1 || state.slot > 1 ||
            state.upgraded > 1 || state.status > NetworkStatus::Connected) return false;
        for (const auto &slot : state.weather.slots)
            if (slot.degrees < -60 || slot.degrees > 60 || slot.sky > Sky::Thunder) return false;
        for (unsigned i=0; i<state.reviews; ++i) {
            const Review &r = history[i];
            if (!r.id || !r.due || r.stage > 3 || (i && history[i-1].id >= r.id)) return false;
        }
        return true;
    }

    bool update(uint32_t today, Action press, bool timer, LevelGroup group = RANDOM,
                uint32_t shuffle = 0, bool choose = false) {
        auto &t = progress.trainer;
        memset(&t, 0, sizeof t);
        t.count = deck.count;
        t.current = NO_CARD;
        t.day = state.day;
        t.groups = deck.levelsReady ? deck.groups : nullptr;
        t.group = deck.effectiveGroup(group);
        t.shuffle = shuffle;
        progress.lastMorning = state.lastMorning;
        for (unsigned i=0; i<deck.count; ++i) {
            uint32_t id = deck.entries[i].id;
            Review *r = find(id);
            if (r != history + state.reviews && r->id == id) {
                t.stage[i] = r->stage;
                t.due[i] = r->due;
            }
            if (state.current == id) t.current = i;
        }
        unsigned previous = t.current;
        if (choose || previous == NO_CARD || !eligible(&t, previous)) {
            // Newly added words after completion, or the displayed word was removed.
            // Do not apply a button press to a word that hasn't been shown yet.
            t.current = NO_CARD;
            advance(progress, today, NONE, timer);
            t.current = previous;
            t.current = next_card(&t);
            t.marked = t.current == previous && previous != NO_CARD ? state.marked : false;
            if (t.current != NO_CARD && t.stage[t.current] == 0 && t.due[t.current] &&
                t.due[t.current] != UINT32_MAX) t.marked = true;
            if (t.current != previous && !t.marked) schedule(&t);
        } else {
            t.marked = state.marked;
            advance(progress, today, press, timer);
            if (previous != t.current &&
                !remember(deck.entries[previous].id, t.due[previous], t.stage[previous])) return false;
        }
        state.day = t.day;
        state.lastMorning = progress.lastMorning;
        state.marked = t.marked;
        state.current = t.current == NO_CARD ? 0 : deck.entries[t.current].id;
        return !state.current || remember(state.current, t.due[t.current], t.stage[t.current]);
    }
};

template<class Preferences, class ReadHistory>
bool restoreState(Preferences &prefs, Study &study, State &before, ReadHistory readHistory) {
    if (prefs.isKey("studyV2")) {
        if (prefs.getBytesLength("studyV2") != sizeof before ||
            prefs.getBytes("studyV2", &before, sizeof before) != sizeof before) return false;
        study.state = before;
        return readHistory(study);
    }
    if (!prefs.isKey("study60")) return true;
    LegacyState old;
    return prefs.getBytesLength("study60") == sizeof old &&
           prefs.getBytes("study60", &old, sizeof old) == sizeof old &&
           study.migrate(old) && study.validHistory();
}
