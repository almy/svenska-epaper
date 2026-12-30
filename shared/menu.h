#pragma once
#include "trainer.h"

typedef enum { BEGINNER, INTERMEDIATE, ADVANCED, RANDOM } LevelGroup;
typedef enum { MENU_WAIT, MENU_REDRAW, MENU_CHOOSE, MENU_TIMEOUT, MENU_POWER_OFF } MenuEvent;
enum { MENU_IDLE_MS = 15000 };
typedef struct {
    Button boot, power;
    uint32_t active;
    LevelGroup choice;
} LevelMenu;

static inline MenuEvent poll_menu(LevelMenu *menu, bool bootDown, bool powerDown, uint32_t ms) {
    Action bootAction = poll_button(&menu->boot, bootDown, ms);
    Action powerAction = poll_button(&menu->power, powerDown, ms);
    if (bootDown || powerDown) menu->active = ms;
    if (powerAction == DIFFICULT) return MENU_POWER_OFF;
    if (powerAction == KNOWN) return MENU_CHOOSE;
    if (bootAction == KNOWN) {
        menu->choice = (LevelGroup)((menu->choice + 1) % 4);
        menu->active = ms;
        return MENU_REDRAW;
    }
    return ms - menu->active >= MENU_IDLE_MS ? MENU_TIMEOUT : MENU_WAIT;
}
