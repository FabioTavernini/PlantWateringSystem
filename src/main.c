#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define RELAY_COUNT 4


static const char *TAG = "PWS";

static const gpio_num_t RELAYS[RELAY_COUNT] = {
    GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_18};


void app_main(void)
{
    ESP_LOGI(TAG, "Initializing %d relay pins", RELAY_COUNT);
    for (int i = 0; i < RELAY_COUNT; i++) {
        gpio_reset_pin(RELAYS[i]);
        gpio_set_direction(RELAYS[i], GPIO_MODE_OUTPUT);
        gpio_set_level(RELAYS[i], 1);
        ESP_LOGI(TAG, "GPIO %d ready", RELAYS[i]);
    }

    ESP_LOGI(TAG, "Starting relay loop");
    while (1) {
        for (int i = 0; i < RELAY_COUNT; i++) {
            ESP_LOGI(TAG, "Relay %d ON (GPIO %d)", i, RELAYS[i]);
            gpio_set_level(RELAYS[i], 0);
            vTaskDelay(pdMS_TO_TICKS(5000));
            gpio_set_level(RELAYS[i], 1);
            ESP_LOGI(TAG, "Relay %d OFF", i);
        }
    }

}