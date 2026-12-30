#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_sntp.h>
#include <atomic>
#include "forecast.h"
#include "daily.h"

static std::atomic<bool> synced;

bool syncClock() {
    esp_sntp_set_time_sync_notification_cb([](timeval *) { synced.store(true); });
    configTzTime(stockholm, "pool.ntp.org", "time.cloudflare.com");
    for (int i=0; i<60 && !synced.load(); ++i) delay(100);
    return synced.load();
}

bool fetchForecast(uint32_t day, Forecast &forecast) {
    esp_http_client_config_t config{};
    config.url = "https://api.open-meteo.com/v1/forecast?latitude=59.3293&longitude=18.0686"
                 "&hourly=temperature_2m,weather_code,is_day&timezone=Europe%2FStockholm&forecast_days=1";
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.disable_auto_redirect = true;
    config.timeout_ms = 6500;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    static char body[4096];
    bool ok = false;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        int64_t len = esp_http_client_fetch_headers(client);
        if (len >= 0 && len <= static_cast<int64_t>(sizeof body) && esp_http_client_get_status_code(client) == 200) {
            int n = esp_http_client_read_response(client, body, sizeof body);
            ok = n > 0 && esp_http_client_is_complete_data_received(client) &&
                 parseForecast(body, n, day, forecast);
        }
        esp_http_client_close(client);
    }
    esp_http_client_cleanup(client);
    return ok;
}
