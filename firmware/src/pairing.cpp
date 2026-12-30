#include <Arduino.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <mbedtls/gcm.h>
#include <mbedtls/platform_util.h>
#include "pairing.h"

namespace {
constexpr uint8_t context[] = "svenska-wifi-v1";
constexpr const char *files[] = {"/svenska/wifi0.bin", "/svenska/wifi1.bin"};

struct Secret {
    char ssid[33], password[64];
    uint8_t unixTime[4];
    ~Secret() { mbedtls_platform_zeroize(this, sizeof *this); }
};

struct Key {
    uint8_t bytes[32], slot;
    ~Key() { mbedtls_platform_zeroize(this, sizeof *this); }
};

struct Envelope {
    uint8_t nonce[12], encrypted[sizeof(Secret)], tag[16];
};
static_assert(sizeof(Key) == 33 && sizeof(Envelope) == 129);

bool decrypt(const Key &key, const Envelope &record, Secret &plain) {
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    int result = mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key.bytes, 256);
    if (!result) {
        result = mbedtls_gcm_auth_decrypt(&ctx, sizeof plain, record.nonce, sizeof record.nonce,
            context, sizeof context - 1, record.tag, sizeof record.tag, record.encrypted,
            reinterpret_cast<uint8_t *>(&plain));
    }
    mbedtls_gcm_free(&ctx);
    return result == 0 && plain.ssid[0] && !plain.ssid[32] &&
           !plain.password[63] && strlen(plain.password) >= 8;
}

bool readSecret(const Key &key, Secret &plain) {
    if (key.slot > 1) return false;
    File file = SD_MMC.open(files[key.slot], FILE_READ);
    Envelope record;
    return file && file.size() == sizeof record &&
           file.read(reinterpret_cast<uint8_t *>(&record), sizeof record) == sizeof record &&
           decrypt(key, record, plain);
}

bool receive(Preferences &prefs) {
    Key previous{}, next{};
    Envelope record;
    Secret plain{};
    if (prefs.isKey("pair")) {
        if (prefs.getBytes("pair", &previous, sizeof previous) != sizeof previous || previous.slot > 1)
            return false;
        next.slot = 1 - previous.slot;
    }
    Serial.println("SV1 SEND");
    if (Serial.readBytes(next.bytes, 32) != 32 ||
        Serial.readBytes(reinterpret_cast<uint8_t *>(&record), sizeof record) != sizeof record ||
        !decrypt(next, record, plain)) return false;

    // Do not replace the active key until the other slot has been read back and authenticated.
    File file = SD_MMC.open(files[next.slot], FILE_WRITE);
    if (!file || file.write(reinterpret_cast<const uint8_t *>(&record), sizeof record) != sizeof record)
        return false;
    file.close();
    if (!readSecret(next, plain) || prefs.putBytes("pair", &next, sizeof next) != sizeof next)
        return false;
    uint32_t epoch;
    memcpy(&epoch, plain.unixTime, sizeof epoch);
    timeval clock = {static_cast<time_t>(epoch), 0};
    return settimeofday(&clock, nullptr) == 0;
}
}

bool pairUSB(Preferences &prefs, bool sdReady) {
    Serial.setTimeout(2000);
    uint32_t start = millis();
    while (millis() - start < 20000) {
        if (!Serial.isPlugged() && millis() - start > 1200) break;
        if (Serial) {
            Serial.println(sdReady ? "SV1 READY" : "SV1 SD ERROR");
            if (sdReady && Serial.available()) {
                char request[5];
                if (Serial.readBytes(request, sizeof request) == sizeof request &&
                    !memcmp(request, "PAIR\n", sizeof request)) {
                    bool ok = receive(prefs);
                    Serial.println(ok ? "SV1 SAVED" : "SV1 ERROR");
                    Serial.flush();
                    return ok;
                }
            }
        }
        delay(200);
    }
    return false;
}

NetworkStatus connectSaved(Preferences &prefs) {
    if (!prefs.isKey("pair")) return NetworkStatus::Unpaired;
    Key key{};
    Secret plain{};
    if (prefs.getBytes("pair", &key, sizeof key) != sizeof key || !readSecret(key, plain))
        return NetworkStatus::Invalid;

    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_STA) || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK)
        return NetworkStatus::Offline;
    WiFi.setAutoReconnect(false);
    WiFi.begin(plain.ssid, plain.password);
    for (int i = 0; i < 120 && !WiFi.isConnected(); ++i) delay(100);
    return WiFi.isConnected() ? NetworkStatus::Connected : NetworkStatus::Offline;
}
