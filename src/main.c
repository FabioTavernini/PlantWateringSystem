#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "relay.h"
#include "plants.h"
#include "watering.h"
#include "scheduler.h"
#include "wifi.h"
#include "timesync.h"
#include "webserver.h"

static const char* TAG = "main";

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition issue, erasing...");
        nvs_flash_erase();
        nvs_flash_init();
    }

    esp_netif_init();
    esp_event_loop_create_default();

    relay_init();
    plants_init();
    watering_init();
    scheduler_init();

    wifi_init();
    wifi_wait_connected();

    timesync_init();
    webserver_start();

    ESP_LOGI(TAG, "Ready");
}
