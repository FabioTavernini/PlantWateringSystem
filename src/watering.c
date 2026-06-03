#include "watering.h"
#include "relay.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_log.h"

static const char* TAG = "watering";

typedef struct { int plant_idx; int duration_s; } WateringReq;

static QueueHandle_t     s_queue;
static SemaphoreHandle_t s_mutex;
static volatile bool     s_abort;
static WateringStatus    s_status;

static void watering_task(void* arg) {
    WateringReq req;
    while (1) {
        if (xQueueReceive(s_queue, &req, portMAX_DELAY) != pdTRUE) continue;

        s_abort = false;

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_status = (WateringStatus){
            .active = true,
            .plant_idx = req.plant_idx,
            .duration_s = req.duration_s,
            .remaining_s = req.duration_s,
        };
        xSemaphoreGive(s_mutex);

        ESP_LOGI(TAG, "Start plant %d for %d s", req.plant_idx, req.duration_s);

        relay_set(VALVE_BASE_IDX + req.plant_idx, true);
        vTaskDelay(pdMS_TO_TICKS(2000));
        relay_set(PUMP_RELAY_IDX, true);

        for (int elapsed = 0; elapsed < req.duration_s && !s_abort; elapsed++) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            xSemaphoreTake(s_mutex, portMAX_DELAY);
            s_status.remaining_s = req.duration_s - elapsed - 1;
            xSemaphoreGive(s_mutex);
        }

        /* always stop pump before closing valve */
        relay_set(PUMP_RELAY_IDX, false);
        vTaskDelay(pdMS_TO_TICKS(2000));
        relay_set(VALVE_BASE_IDX + req.plant_idx, false);

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_status.active = false;
        xSemaphoreGive(s_mutex);

        ESP_LOGI(TAG, "Done (plant %d)", req.plant_idx);
    }
}

void watering_init(void) {
    s_queue = xQueueCreate(1, sizeof(WateringReq));
    s_mutex = xSemaphoreCreateMutex();
    s_status = (WateringStatus){0};
    xTaskCreate(watering_task, "watering", 4096, NULL, 5, NULL);
}

bool watering_start(int plant_idx, int duration_s) {
    if (plant_idx < 0 || plant_idx >= VALVE_COUNT) return false;
    if (duration_s <= 0 || duration_s > 3600) return false;

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool active = s_status.active;
    xSemaphoreGive(s_mutex);
    if (active) return false;

    WateringReq req = { plant_idx, duration_s };
    return xQueueSend(s_queue, &req, 0) == pdTRUE;
}

void watering_stop(void) {
    s_abort = true;
}

WateringStatus watering_get_status(void) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    WateringStatus s = s_status;
    xSemaphoreGive(s_mutex);
    return s;
}
