#include <Arduino.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <WiFi.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_random.h>
#include <freertos/semphr.h>
#include "clock.h"
#include "progress.h"
#include "assets.h"

extern "C" uint8_t *screen_buffer(void);
extern "C" const char *screen_refresh(int marked);
bool syncClock();
bool fetchForecast(uint32_t day, Forecast &forecast);

namespace {
constexpr gpio_num_t boot = GPIO_NUM_0, interrupt = GPIO_NUM_5, battery = GPIO_NUM_17;
constexpr gpio_num_t power = GPIO_NUM_18, panelOff = GPIO_NUM_6, audioOff = GPIO_NUM_42;
constexpr char deckPath[] = "/svenska/deck.sv1";
constexpr char levelsPath[] = "/svenska/levels.bin";
constexpr char legacyPath[] = "/svenska/07d478bd.bin";
constexpr const char *slots[] = {"/svenska/review0.bin", "/svenska/review1.bin"};
static_assert(sizeof symbols == 7 * 24 * 3 && sizeof temperatures == 121 * 24 * 5);
RTC_DATA_ATTR time_t offlineDeadline;

bool readHistory(Study &study) {
    const State &s = study.state;
    if (s.slot > 1 || !s.reviews || s.reviews > COUNT) return false;
    File file = SD_MMC.open(slots[s.slot], FILE_READ);
    size_t bytes = s.reviews * sizeof(Review);
    return file && file.size() == bytes && readBlocks(file, study.history, bytes) &&
           checksum(study.history, bytes) == s.crc && study.validHistory();
}

bool loadState(Preferences &prefs, Study &study, State &before) {
    return restoreState(prefs, study, before, readHistory);
}

void powerOff() {
    gpio_set_level(battery, 0);
    delay(200);
    // USB may keep the processor alive after the battery latch is off.
    gpio_set_level(battery, 1);
}

struct MenuRefresh {
    SemaphoreHandle_t done;
    const char *error = nullptr;
};

void refreshMenu(void *context) {
    auto &refresh = *static_cast<MenuRefresh *>(context);
    refresh.error = screen_refresh(0);
    xSemaphoreGive(refresh.done);
    vTaskDelete(nullptr);
}

bool selectLevel(LevelGroup &choice) {
    LevelMenu menu{};
    menu.choice = choice;
    menu.active = millis();
    // Buttons held during startup must be released before they count as a tap.
    menu.boot = {digitalRead(boot) == LOW, digitalRead(boot) == LOW, true, millis(), millis()};
    menu.power = {digitalRead(power) == LOW, digitalRead(power) == LOW, false, millis(), millis()};
    MenuRefresh refresh{xSemaphoreCreateBinary()};
    if (!refresh.done) {
        Serial.println("ERROR: cannot allocate menu refresh");
        return false;
    }
    bool drawing = false, redraw = true, chosen = false, closed = false;
    while (!closed || drawing) {
        if (drawing && xSemaphoreTake(refresh.done, 0) == pdTRUE) {
            drawing = false;
            if (refresh.error) {
                Serial.print(refresh.error);
                closed = true;
                chosen = false;
            }
        }
        if (!closed) {
            MenuEvent event = poll_menu(&menu, digitalRead(boot) == LOW, digitalRead(power) == LOW, millis());
            if (event == MENU_POWER_OFF) {
                powerOff();
                closed = true;
            } else if (event == MENU_CHOOSE) {
                chosen = true;
                closed = true;
            } else if (event == MENU_TIMEOUT) closed = true;
            else if (event == MENU_REDRAW) redraw = true;
        }
        if (!closed && !drawing && redraw) {
            memcpy(screen_buffer(), levelMenus + unsigned(menu.choice) * 5000, 5000);
            // Keep sampling PWR during the blocking e-paper refresh.
            if (xTaskCreate(refreshMenu, "level display", 4096, &refresh, 1, nullptr) != pdPASS) {
                Serial.println("ERROR: cannot start menu refresh");
                closed = true;
            } else {
                drawing = true;
                redraw = false;
            }
        }
        delay(5);
    }
    vSemaphoreDelete(refresh.done);
    if (chosen) choice = menu.choice;
    return chosen;
}

bool saveState(Preferences &prefs, Study &study, const State &before) {
    State &s = study.state;
    size_t bytes = s.reviews * sizeof(Review);
    s.crc = checksum(study.history, bytes);
    if (s.reviews != before.reviews || s.crc != before.crc) {
        // The previous slot stays live until both readback and the NVS commit succeed.
        s.slot = 1 - before.slot;
        File file = SD_MMC.open(slots[s.slot], FILE_WRITE);
        if (!file) return false;
        alignas(4) uint8_t block[512];
        for (size_t pos=0; pos<bytes; pos+=sizeof block) {
            size_t n = std::min(bytes-pos, sizeof block);
            memcpy(block, reinterpret_cast<const uint8_t *>(study.history) + pos, n);
            if (file.write(block, n) != n) return false;
        }
        file.flush();
        file.close();
        if (!readHistory(study)) return false;
    }
    if (!memcmp(&s, &before, sizeof s)) return true;
    const State snapshot = s;
    return prefs.putBytes("studyV2", &snapshot, sizeof snapshot) == sizeof snapshot;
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
    bool menuRequested = false;
    if (wake & (1ULL << power)) {
        uint32_t started = millis();
        while (!digitalRead(power) && millis() - started < 2000) delay(5);
        if (!digitalRead(power)) {
            powerOff();
        } else menuRequested = true;
    }
    Action press = wake & (1ULL << boot) ? readPress() : NONE;
    Serial.begin(115200);
    setenv("TZ", "UTC0", 1);
    tzset();
    bool rtcReady = Wire.begin(47, 48) && boardClock::restore();
    setenv("TZ", stockholm, 1);
    tzset();
    Preferences prefs;
    State before{};
    void *memory = ps_malloc(sizeof(Study));
    Study *study = memory ? new (memory) Study{} : nullptr;
    bool mounted = SD_MMC.setPins(39, 41, 40) && SD_MMC.begin("/sdcard", true, false, 10000);
    bool storage = mounted && study && prefs.begin("svenska", false) && loadState(prefs, *study, before);
    File file;
    bool sd = false;
    if (storage) {
        bool legacy = !study->state.upgraded && !SD_MMC.exists(deckPath);
        file = SD_MMC.open(legacy ? legacyPath : deckPath, FILE_READ);
        sd = file && study->deck.open(file, legacy);
        if (sd) {
            study->state.upgraded = !legacy;
            Serial.printf("SD: %u cards, %s\n", unsigned(study->deck.count), legacy ? legacyPath : deckPath);
            File levels = SD_MMC.open(levelsPath, FILE_READ);
            if (!levels || !study->deck.openLevels(levels))
                Serial.println("WARN: missing or invalid levels.bin; using Random");
            levels.close();
        }
    }
    if (!mounted) Serial.println("ERROR: microSD unavailable");
    else if (!study) Serial.println("ERROR: PSRAM unavailable");
    else if (!storage) Serial.println("ERROR: cannot restore progress");
    else if (!sd) Serial.println("ERROR: missing or invalid SD deck");
    bool paired = cold && storage && pairUSB(prefs, sd);
    if (paired) rtcReady = boardClock::save(time(nullptr));
    auto calendar = calendarAt(time(nullptr));
    bool timer = cause == ESP_SLEEP_WAKEUP_TIMER;
    State &state = study ? study->state : before;
    bool needsWeather = calendar.day ? state.attempted != calendar.day : cold || timer;
    if (sd && (paired || needsWeather)) {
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
    uint8_t *frame = screen_buffer();
    unsigned index = NO_CARD;
    if (sd) {
        LevelGroup choice = study->deck.effectiveGroup(loadChoice(prefs));
        uint32_t shuffle = esp_random() | 1u;
        storage = study->update(calendar.day, press, timer, choice, shuffle);
        if (!storage) Serial.println("ERROR: review storage full");
        if (storage && menuRequested && selectLevel(choice)) {
            LevelGroup effective = study->deck.effectiveGroup(choice);
            if (effective != choice) Serial.println("WARN: selected group unavailable; using Random");
            choice = effective;
            storage = study->update(calendar.day, NONE, false, choice, esp_random() | 1u, true);
            if (!storage) Serial.println("ERROR: review storage full");
            if (storage) {
                storage = saveState(prefs, *study, before);
                if (storage) {
                    before = state;
                    storage = saveChoice(prefs, choice);
                    if (!storage) Serial.println("ERROR: level choice write failed");
                } else Serial.println("ERROR: progress write failed");
            }
        }
        index = study->progress.trainer.current;
        if (storage && index == NO_CARD)
            memcpy(frame, study->deck.effectiveGroup(choice) == RANDOM ? finished : groupFinished, cardSize);
        else if (storage && !study->deck.read(file, index, frame)) {
            Serial.printf("ERROR: SD card image %u missing or corrupt\n", index);
            sd = false;
        }
    }
    file.close();
    if (sd && storage) {
        storage = saveState(prefs, *study, before);
        if (!storage) Serial.println("ERROR: progress write failed");
    }
    SD_MMC.end();
    prefs.end();
    if (!mounted || (storage && !sd)) memcpy(frame, deckError, cardSize);
    else if (!storage) memcpy(frame, saveError, cardSize);
    drawRow(frame + cardSize, state, calendar.day, sd, !mounted || storage);
    const char *error = screen_refresh(sd && storage && state.marked);
    if (error) Serial.print(error);
    else if (cold && Serial) {
        if (sd && storage)
            Serial.printf("SV1 DISPLAY OK: SD, index %u of %u cards\n", index, unsigned(study->deck.count));
        Serial.flush();
    }
    sleepUntilMorning(rtcReady);
}
