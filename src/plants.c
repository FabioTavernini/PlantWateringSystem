#include "plants.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>

static const char* TAG = "plants";

static char s_names[PLANT_COUNT][PLANT_NAME_MAX] = {
    "Plant 1", "Plant 2", "Plant 3"
};

void plants_init(void) {
    nvs_handle_t h;
    if (nvs_open("plants", NVS_READONLY, &h) != ESP_OK) return;
    char key[12];
    for (int i = 0; i < PLANT_COUNT; i++) {
        snprintf(key, sizeof(key), "name_%d", i);
        size_t len = PLANT_NAME_MAX;
        nvs_get_str(h, key, s_names[i], &len);
    }
    nvs_close(h);
    for (int i = 0; i < PLANT_COUNT; i++) {
        ESP_LOGI(TAG, "Plant %d: %s", i, s_names[i]);
    }
}

const char* plants_get_name(int idx) {
    if (idx < 0 || idx >= PLANT_COUNT) return "";
    return s_names[idx];
}

void plants_set_name(int idx, const char* name) {
    if (idx < 0 || idx >= PLANT_COUNT || !name) return;
    strncpy(s_names[idx], name, PLANT_NAME_MAX - 1);
    s_names[idx][PLANT_NAME_MAX - 1] = '\0';

    nvs_handle_t h;
    if (nvs_open("plants", NVS_READWRITE, &h) != ESP_OK) return;
    char key[12];
    snprintf(key, sizeof(key), "name_%d", idx);
    nvs_set_str(h, key, s_names[idx]);
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Plant %d renamed: %s", idx, s_names[idx]);
}
