#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifndef DECK_COUNT
#define DECK_COUNT 50
#endif
enum { COUNT = DECK_COUNT, NO_CARD = COUNT };
typedef enum { NONE, KNOWN, DIFFICULT, MORNING } Action;
typedef struct {
    bool raw, down, held;
    uint32_t changed, started;
} Button;

static Action poll_button(Button *b, bool down, uint32_t ms) {
    if (down != b->raw) {
        b->raw = down;
        b->changed = ms;
    }
    if (down != b->down && ms - b->changed >= 30) {
        b->down = down;
        if (down) {
            b->started = b->changed;
            b->held = false;
        } else if (!b->held) {
            return b->changed - b->started >= 2000 ? DIFFICULT : KNOWN;
        }
    }
    if (down && b->down && !b->held && ms - b->started >= 2000) {
        b->held = true;
        return DIFFICULT;
    }
    return NONE;
}

typedef struct {
    uint32_t day, due[COUNT];
    uint8_t stage[COUNT];
    uint16_t current, count;
    bool marked;
    const uint8_t *groups;
    uint8_t group;
    uint32_t shuffle;
} Trainer;

static bool eligible(const Trainer *t, unsigned i) {
    return i < t->count && (!t->groups || t->group == 3 || t->groups[i] == t->group);
}

static uint32_t shuffled_rank(const Trainer *t, unsigned i) {
    if (!t->shuffle) return i;
    uint32_t x = t->shuffle + i * 0x9e3779b9u;
    x = (x ^ (x >> 16)) * 0x85ebca6bu;
    x = (x ^ (x >> 13)) * 0xc2b2ae35u;
    return x ^ (x >> 16);
}

static void schedule(Trainer *t) {
    static const uint8_t intervals[] = {3, 7, 14, 30};
    unsigned i = t->current;
    if (i == NO_CARD) return;
    t->due[i] = t->day + intervals[t->stage[i]];
    if (t->stage[i] < 3) t->stage[i]++;
}

static unsigned next_card(const Trainer *t) {
    unsigned fresh = NO_CARD, review = NO_CARD, earliest = NO_CARD;
    for (unsigned i=0; i<t->count; i++) {
        if (!eligible(t, i) || i == t->current || t->due[i] == UINT32_MAX) continue;
        if (!t->due[i]) {
            if (fresh == NO_CARD || shuffled_rank(t, i) < shuffled_rank(t, fresh)) fresh = i;
            continue;
        }
        if (earliest == NO_CARD || t->due[i] < t->due[earliest] ||
            (t->due[i] == t->due[earliest] && shuffled_rank(t, i) < shuffled_rank(t, earliest))) earliest = i;
        if (t->due[i] <= t->day && (review == NO_CARD || t->due[i] < t->due[review] ||
            (t->due[i] == t->due[review] && shuffled_rank(t, i) < shuffled_rank(t, review)))) review = i;
    }
    // Give a marked card an intervening word, and keep introducing new vocabulary.
    if (review != NO_CARD && (fresh == NO_CARD || !(t->day & 1))) return review;
    if (fresh != NO_CARD) return fresh;
    if (earliest != NO_CARD) return earliest;
    return !eligible(t, t->current) || t->due[t->current] == UINT32_MAX ? NO_CARD : t->current;
}

static bool apply(Trainer *t, Action action) {
    if (t->current == NO_CARD || action == NONE) return false;
    if (action == DIFFICULT) {
        if (t->marked) return false;
        t->marked = true;
        t->stage[t->current] = 0;
        t->due[t->current] = t->day + 1;
        return true;
    }
    if (action == KNOWN) t->due[t->current] = UINT32_MAX;
    if (action == MORNING) t->day++;
    t->current = next_card(t);
    t->marked = false;
    schedule(t);
    return true;
}
