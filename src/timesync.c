#include "timesync.h"
#include "config.h"
#include "nvs.h"
#include "esp_sntp.h"
#include "esp_log.h"
#include <stdlib.h>
#include <string.h>

static const char* TAG = "timesync";

void timesync_init(void) {
    char tz[64];
    strncpy(tz, DEFAULT_TIMEZONE, sizeof(tz) - 1);
    tz[sizeof(tz) - 1] = '\0';

    nvs_handle_t h;
    if (nvs_open("settings", NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(tz);
        nvs_get_str(h, "timezone", tz, &len);
        nvs_close(h);
    }

    setenv("TZ", tz, 1);
    tzset();
    ESP_LOGI(TAG, "Timezone: %s", tz);

    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    ESP_LOGI(TAG, "SNTP started");
}
