#include "scheduler.h"
#include "watering.h"
#include "relay.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <time.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const char* TAG = "scheduler";

static Schedule s_schedules[MAX_SCHEDULES];
static int      s_count   = 0;
static int      s_next_id = 1;

/* ---- persistence ---- */

/* Very small hand-rolled JSON serializer — avoids pulling in cJSON */
static void save(void) {
    /* rough upper bound: ~120 bytes per entry */
    int buf_size = s_count * 120 + 32;
    char* buf = malloc(buf_size);
    if (!buf) return;

    int pos = 0;
    buf[pos++] = '[';
    for (int i = 0; i < s_count; i++) {
        Schedule* s = &s_schedules[i];
        pos += snprintf(buf + pos, buf_size - pos,
            "%s{\"id\":%d,\"p\":%d,\"d\":%d,\"w\":%d,\"h\":%d,\"m\":%d,\"e\":%d}",
            i ? "," : "",
            s->id, s->plant_idx, s->duration_s,
            (int)s->days, (int)s->hour, (int)s->minute,
            (int)s->enabled);
        if (pos >= buf_size - 4) break;
    }
    buf[pos++] = ']';
    buf[pos]   = '\0';

    nvs_handle_t h;
    if (nvs_open("scheduler", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "sched", buf);
        nvs_commit(h);
        nvs_close(h);
    }
    free(buf);
}

static int parse_int_field(const char* json, const char* key) {
    char search[16];
    snprintf(search, sizeof(search), "\"%s\":", key);
    const char* p = strstr(json, search);
    if (!p) return 0;
    p += strlen(search);
    return (int)strtol(p, NULL, 10);
}

static void load(void) {
    nvs_handle_t h;
    if (nvs_open("scheduler", NVS_READONLY, &h) != ESP_OK) return;

    size_t len = 0;
    if (nvs_get_str(h, "sched", NULL, &len) != ESP_OK) { nvs_close(h); return; }
    char* buf = malloc(len);
    if (!buf) { nvs_close(h); return; }
    nvs_get_str(h, "sched", buf, &len);
    nvs_close(h);

    const char* p = buf;
    while ((p = strchr(p, '{')) && s_count < MAX_SCHEDULES) {
        const char* end = strchr(p, '}');
        if (!end) break;
        int obj_len = (int)(end - p + 2);
        char obj[160];
        if (obj_len > (int)sizeof(obj) - 1) { p = end + 1; continue; }
        memcpy(obj, p, obj_len - 1);
        obj[obj_len - 1] = '\0';

        Schedule* s = &s_schedules[s_count++];
        s->id         = parse_int_field(obj, "id");
        s->plant_idx  = parse_int_field(obj, "p");
        s->duration_s = parse_int_field(obj, "d");
        s->days       = (uint8_t)parse_int_field(obj, "w");
        s->hour       = (uint8_t)parse_int_field(obj, "h");
        s->minute     = (uint8_t)parse_int_field(obj, "m");
        s->enabled    = parse_int_field(obj, "e") != 0;
        if (s->id >= s_next_id) s_next_id = s->id + 1;
        p = end + 1;
    }
    free(buf);
    ESP_LOGI(TAG, "Loaded %d schedules", s_count);
}

/* ---- scheduler task ---- */

static void scheduler_task(void* arg) {
    int last_checked_min = -1;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(15000));

        time_t now = time(NULL);
        if (now < 1000000000L) continue; /* time not synced yet */

        struct tm tm;
        localtime_r(&now, &tm);
        int cur_min = tm.tm_hour * 60 + tm.tm_min;
        if (cur_min == last_checked_min) continue;
        last_checked_min = cur_min;

        for (int i = 0; i < s_count; i++) {
            Schedule* s = &s_schedules[i];
            if (!s->enabled) continue;
            if (s->hour != (uint8_t)tm.tm_hour || s->minute != (uint8_t)tm.tm_min) continue;
            if (!(s->days & (1 << tm.tm_wday))) continue;

            ESP_LOGI(TAG, "Schedule %d: water plant %d for %d s", s->id, s->plant_idx, s->duration_s);
            watering_start(s->plant_idx, s->duration_s);
        }
    }
}

/* ---- public API ---- */

void scheduler_init(void) {
    load();
    xTaskCreate(scheduler_task, "scheduler", 4096, NULL, 3, NULL);
}

int scheduler_add(int plant_idx, int duration_s, uint8_t days, uint8_t hour, uint8_t minute) {
    if (s_count >= MAX_SCHEDULES) return -1;
    if (plant_idx < 0 || plant_idx >= VALVE_COUNT) return -1;
    if (duration_s <= 0 || duration_s > 3600) return -1;

    Schedule* s = &s_schedules[s_count++];
    s->id         = s_next_id++;
    s->plant_idx  = plant_idx;
    s->duration_s = duration_s;
    s->days       = days;
    s->hour       = hour;
    s->minute     = minute;
    s->enabled    = true;
    save();
    ESP_LOGI(TAG, "Added schedule %d", s->id);
    return s->id;
}

bool scheduler_remove(int id) {
    for (int i = 0; i < s_count; i++) {
        if (s_schedules[i].id == id) {
            s_schedules[i] = s_schedules[--s_count];
            save();
            ESP_LOGI(TAG, "Removed schedule %d", id);
            return true;
        }
    }
    return false;
}

int scheduler_get_all(Schedule* out, int max_count) {
    int n = s_count < max_count ? s_count : max_count;
    memcpy(out, s_schedules, n * sizeof(Schedule));
    return n;
}
