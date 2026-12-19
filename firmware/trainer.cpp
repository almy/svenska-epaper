#include <Arduino.h>
#include <SD_MMC.h>
#include <WiFi.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include "clock.h"
#include "forecast.h"
#include "pairing.h"
#include "assets.h"

extern "C" uint8_t *screen_buffer(void);
extern "C" const char *screen_refresh(int marked);
bool syncClock();
bool fetchForecast(uint32_t day, Forecast &forecast);

namespace {
constexpr gpio_num_t boot = GPIO_NUM_0, interrupt = GPIO_NUM_5, battery = GPIO_NUM_17;
constexpr gpio_num_t power = GPIO_NUM_18, panelOff = GPIO_NUM_6, audioOff = GPIO_NUM_42;
constexpr size_t cardSize = 25 * 176;
static_assert(sizeof deck == COUNT * cardSize);
static_assert(sizeof symbols == 7 * 24 * 3 && sizeof temperatures == 121 * 24 * 5);
RTC_DATA_ATTR time_t offlineDeadline;

struct State {
    Progress progress;
    Forecast weather;
    uint32_t attempted;
    NetworkStatus status;
};

bool loadState(Preferences &prefs, State &s) {
    if (!prefs.isKey("study60")) {
        schedule(&s.progress.trainer);
        return true;
    }
    if (prefs.getBytesLength("study60") != sizeof s ||
        prefs.getBytes("study60", &s, sizeof s) != sizeof s) return false;
    const Trainer &t = s.progress.trainer;
    if (t.current > NO_CARD) return false;
    for (auto stage : t.stage) if (stage > 3) return false;
    for (auto slot : s.weather.slots)
        if (slot.degrees < -60 || slot.degrees > 60 || slot.sky > Sky::Thunder) return false;
    return true;
}

bool readDeck(const char *path, size_t offset, size_t length, uint8_t *frame) {
    File file = SD_MMC.open(path, FILE_READ);
    if (!file || file.size() != sizeof deck) {
        Serial.printf("SD: %s expected %u bytes, found %u\n", path, unsigned(sizeof deck),
                      file ? unsigned(file.size()) : 0);
        return false;
    }
    if (offset && !file.seek(offset)) {
        Serial.printf("SD: seek failed at %u\n", unsigned(offset));
        return false;
    }
    // Keep SD transfers small and in internal RAM, including verification of a staged deck.
    alignas(4) uint8_t block[512];
    while (length) {
        size_t n = length < sizeof block ? length : sizeof block;
        if (file.read(block, n) != n) {
            Serial.printf("SD: short read at %u\n", unsigned(offset));
            return false;
        }
        if (memcmp(block, deck + offset, n)) {
            Serial.printf("SD: deck mismatch at %u\n", unsigned(offset));
            return false;
        }
        if (frame) {
            memcpy(frame, block, n);
            frame += n;
        }
        offset += n;
        length -= n;
    }
    return true;
}

bool installDeck(bool replace) {
    const char *temp = "/svenska/install.tmp";
    const char *backup = DECK_PATH ".bad";
    if (replace && SD_MMC.exists(backup)) {
        Serial.println("SD: previous failed deck already saved; not overwriting it");
        return false;
    }
    File file = SD_MMC.open(temp, FILE_WRITE);
    if (!file) return false;
    alignas(4) uint8_t block[512];
    for (size_t pos=0; pos<sizeof deck; pos+=sizeof block) {
        size_t left = sizeof deck - pos;
        size_t n = left < sizeof block ? left : sizeof block;
        memcpy(block, deck + pos, n);
        if (file.write(block, n) != n) {
            Serial.printf("SD: short write at %u\n", unsigned(pos));
            return false;
        }
    }
    file.flush();
    file.close();
    if (!readDeck(temp, 0, sizeof deck, nullptr)) return false;
    if (replace && !SD_MMC.rename(DECK_PATH, backup)) return false;
    if (!SD_MMC.rename(temp, DECK_PATH)) return false;
    Serial.println("SD: verified all 60 cards");
    return true;
}

bool mountDeck(bool cold) {
    if (!SD_MMC.setPins(39, 41, 40) || !SD_MMC.begin("/sdcard", true, false, 10000))
        return false;
    if (!SD_MMC.exists("/svenska") && !SD_MMC.mkdir("/svenska")) return false;
    if (!SD_MMC.exists(DECK_PATH)) return installDeck(false);
    if (cold && !readDeck(DECK_PATH, 0, sizeof deck, nullptr)) return installDeck(true);
    return true;
}

void drawRow(uint8_t *row, const State &state, uint32_t today, bool sd, bool saved) {
    const uint8_t *message = nullptr;
    if (!saved) message = errorRow;
    else if (!sd) message = sdRow;
    else if (state.status == NetworkStatus::Unpaired) message = setupRow;
    else if (state.status == NetworkStatus::Invalid) message = keyRow;
    else if (!today || state.weather.day != today) message = offlineRow;
    if (message) {
        memcpy(row, message, 600);
        return;
    }
    memset(row, 0xff, 600);
    for (int i=0; i<3; ++i) {
        const Slot &slot = state.weather.slots[i];
        for (int y=0; y<24; ++y) {
            uint8_t *p = row + y*25 + i*8;
            memcpy(p, symbols + (static_cast<int>(slot.sky)*24+y)*3, 3);
            memcpy(p+3, temperatures + ((slot.degrees+60)*24+y)*5, 5);
        }
    }
}

void enablePower(gpio_num_t pin) {
    gpio_set_level(pin, 1);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_hold_dis(pin);
}

Action readPress() {
    // EXT1 latches the press even when the finger is gone before setup() runs.
    Button button{true, true, false, 0, 0};
    for (;;) {
        Action action = poll_button(&button, digitalRead(boot) == LOW, millis());
        if (action != NONE) return action;
        delay(5);
    }
}

void sleepUntilMorning(bool rtcReady) {
    uint32_t start = millis();
    while ((!digitalRead(boot) || !digitalRead(power)) && millis()-start < 3000) delay(20);
    time_t now = time(nullptr);
    Calendar cal = calendarAt(now);
    if (!cal.day) {
        if (offlineDeadline <= now) offlineDeadline = now + 86400;
        cal.next = offlineDeadline;
    }
    bool alarm = cal.day && rtcReady && boardClock::alarm(cal.next);
    Wire.end();
    uint64_t mask = 0;
    for (auto pin : {boot, power, interrupt}) {
        if (pin == interrupt && !alarm) continue;
        pinMode(pin, INPUT_PULLUP);
        if (!digitalRead(pin)) {
            if (pin == interrupt) alarm = false;
            continue; // A stuck button must not create an endless wake cycle.
        }
        rtc_gpio_pulldown_dis(pin);
        rtc_gpio_pullup_en(pin);
        mask |= 1ULL << pin;
    }
    if (mask) ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW));
    // The internal timer backs up the external clock if its interrupt is missed.
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup((cal.next - now + (alarm ? 600 : 0)) * 1000000ULL));
    for (auto pin : {battery, panelOff, audioOff}) ESP_ERROR_CHECK(gpio_hold_en(pin));
    gpio_deep_sleep_hold_en();
    esp_deep_sleep_start();
}
}

void runTrainer() {
    enablePower(battery);
    enablePower(panelOff);
    enablePower(audioOff);
    gpio_deep_sleep_hold_dis();
    auto cause = esp_sleep_get_wakeup_cause();
    bool cold = cause == ESP_SLEEP_WAKEUP_UNDEFINED;
    uint64_t wake = cause == ESP_SLEEP_WAKEUP_EXT1 ? esp_sleep_get_ext1_wakeup_status() : 0;
    for (auto pin : {boot, power, interrupt}) {
        rtc_gpio_deinit(pin);
        pinMode(pin, INPUT_PULLUP);
    }
    if (wake & (1ULL << power)) {
        while (!digitalRead(power) && millis() < 2000) delay(10);
        if (!digitalRead(power)) {
            gpio_set_level(battery, 0);
            delay(200);
            // USB power can keep the processor alive even when the battery latch is off.
            gpio_set_level(battery, 1);
        }
    }
    Action press = wake & (1ULL << boot) ? readPress() : NONE;
    Serial.begin(115200);
    setenv("TZ", "UTC0", 1);
    tzset();
    bool rtcReady = Wire.begin(47, 48) && boardClock::restore();
    setenv("TZ", stockholm, 1);
    tzset();
    Preferences prefs;
    State state{};
    bool storage = prefs.begin("svenska", false) && loadState(prefs, state);
    if (!storage) {
        Serial.println("ERROR: cannot restore progress");
        state = {};
        schedule(&state.progress.trainer);
    }
    const State before = state;
    bool sd = mountDeck(cold);
    if (!sd) Serial.println("ERROR: microSD unavailable; using embedded cards");
    bool paired = cold && storage && pairUSB(prefs, sd);
    if (paired) rtcReady = boardClock::save(time(nullptr));
    auto calendar = calendarAt(time(nullptr));
    bool timer = cause == ESP_SLEEP_WAKEUP_TIMER;
    bool needsWeather = calendar.day ? state.attempted != calendar.day : cold || timer;
    if (storage && sd && (paired || needsWeather)) {
        state.status = connectSaved(prefs);
        if (state.status == NetworkStatus::Offline) Serial.println("ERROR: Wi-Fi connection failed");
        if (state.status == NetworkStatus::Invalid) Serial.println("ERROR: invalid Wi-Fi pairing");
        if (state.status == NetworkStatus::Connected) {
            if (syncClock()) rtcReady = boardClock::save(time(nullptr));
            else Serial.println("WARN: time sync unavailable");
            calendar = calendarAt(time(nullptr));
            if (calendar.day && (paired || state.attempted != calendar.day) &&
                !fetchForecast(calendar.day, state.weather)) {
                Serial.println("ERROR: forecast unavailable");
            }
        }
        WiFi.mode(WIFI_OFF);
        state.attempted = calendar.day;
    }
    advance(state.progress, calendar.day, press, timer);
    const Trainer &t = state.progress.trainer;
    uint8_t *frame = screen_buffer();
    if (t.current == NO_CARD) {
        memcpy(frame, finished, cardSize);
    } else if (!sd || !readDeck(DECK_PATH, t.current * cardSize, cardSize, frame)) {
        Serial.println("ERROR: SD deck unavailable or corrupt");
        sd = false;
        memcpy(frame, deck + t.current * cardSize, cardSize);
    }
    SD_MMC.end();
    if (storage && (memcmp(&before, &state, sizeof state) || !prefs.isKey("study60"))) {
        storage = prefs.putBytes("study60", &state, sizeof state) == sizeof state;
        if (!storage) Serial.println("ERROR: progress write failed");
    }
    prefs.end();
    drawRow(frame + cardSize, state, calendar.day, sd, storage);
    const char *error = screen_refresh(t.marked);
    if (error) Serial.print(error);
    else if (cold && Serial) {
        Serial.printf("SV1 DISPLAY OK: %s, index %u\n", sd ? "SD" : "embedded", unsigned(t.current));
        Serial.flush();
    }
    sleepUntilMorning(rtcReady);
}
