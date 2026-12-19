#include <stdint.h>
#include "esp_rom_sys.h"
#include "lut.h"
#define ets_delay_us esp_rom_delay_us
#include "panel.h"

uint8_t *screen_buffer(void) { return frame; }

const char *screen_refresh(int marked) {
    if (marked) bookmark();
    return refresh();
}
