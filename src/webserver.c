#include "webserver.h"
#include "plants.h"
#include "watering.h"
#include "scheduler.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const char* TAG = "webserver";

/* HTML page — generated from index.html by extra_scripts/pre_embed_html.py */
#include "web_ui_data.h"

/* ---- JSON helpers ---- */

static bool json_int(const char* json, const char* key, int* out) {
    char search[40];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* p = strstr(json, search);
    if (!p) return false;
    p += strlen(search);
    while (*p == ' ' || *p == ':') p++;
    char* end;
    *out = (int)strtol(p, &end, 10);
    return end != p;
}

static bool json_str(const char* json, const char* key, char* out, int max_len) {
    char search[40];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* p = strstr(json, search);
    if (!p) return false;
    p += strlen(search);
    while (*p == ' ' || *p == ':') p++;
    if (*p != '"') return false;
    p++;
    int i = 0;
    while (*p && *p != '"' && i < max_len - 1) {
        if (*p == '\\' && *(p + 1)) { p++; }
        out[i++] = *p++;
    }
    out[i] = '\0';
    return true;
}

/* ---- body reader ---- */

static esp_err_t read_body(httpd_req_t* req, char** out, int max_len) {
    int len = req->content_len;
    if (len <= 0 || len > max_len) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Body too large or missing");
        return ESP_FAIL;
    }
    char* buf = malloc(len + 1);
    if (!buf) { httpd_resp_send_500(req); return ESP_ERR_NO_MEM; }
    int got = 0;
    while (got < len) {
        int r = httpd_req_recv(req, buf + got, len - got);
        if (r <= 0) { free(buf); httpd_resp_send_500(req); return ESP_FAIL; }
        got += r;
    }
    buf[len] = '\0';
    *out = buf;
    return ESP_OK;
}

static void send_json(httpd_req_t* req, const char* json) {
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_sendstr(req, json);
}

static void send_ok(httpd_req_t* req) {
    send_json(req, "{\"ok\":true}");
}

static void send_err(httpd_req_t* req, const char* msg) {
    char buf[128];
    snprintf(buf, sizeof(buf), "{\"error\":\"%s\"}", msg);
    httpd_resp_set_status(req, "400 Bad Request");
    send_json(req, buf);
}

/* ---- GET / ---- */

static esp_err_t root_handler(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_send(req, WEB_UI_HTML, (ssize_t)WEB_UI_HTML_LEN);
    return ESP_OK;
}

/* ---- GET /api/status ---- */

static esp_err_t status_get(httpd_req_t* req) {
    WateringStatus s = watering_get_status();
    char buf[96];
    snprintf(buf, sizeof(buf),
             "{\"active\":%s,\"plant\":%d,\"duration_s\":%d,\"remaining_s\":%d}",
             s.active ? "true" : "false",
             s.plant_idx, s.duration_s, s.remaining_s);
    send_json(req, buf);
    return ESP_OK;
}

/* ---- GET /api/plants ---- */

static esp_err_t plants_get(httpd_req_t* req) {
    char buf[256];
    int pos = 0;
    buf[pos++] = '[';
    for (int i = 0; i < PLANT_COUNT; i++) {
        const char* name = plants_get_name(i);
        pos += snprintf(buf + pos, sizeof(buf) - pos,
                        "%s{\"idx\":%d,\"name\":\"%s\"}", i ? "," : "", i, name);
    }
    buf[pos++] = ']';
    buf[pos]   = '\0';
    send_json(req, buf);
    return ESP_OK;
}

/* ---- POST /api/plants ---- */

static esp_err_t plants_post(httpd_req_t* req) {
    char* body = NULL;
    if (read_body(req, &body, 256) != ESP_OK) return ESP_OK;

    int idx;
    char name[PLANT_NAME_MAX];
    if (!json_int(body, "idx", &idx) || !json_str(body, "name", name, sizeof(name))) {
        free(body);
        send_err(req, "Expected idx and name");
        return ESP_OK;
    }
    free(body);

    if (idx < 0 || idx >= PLANT_COUNT) { send_err(req, "Invalid plant index"); return ESP_OK; }
    if (name[0] == '\0')               { send_err(req, "Name cannot be empty"); return ESP_OK; }

    plants_set_name(idx, name);
    send_ok(req);
    return ESP_OK;
}

/* ---- POST /api/water ---- */

static esp_err_t water_post(httpd_req_t* req) {
    char* body = NULL;
    if (read_body(req, &body, 128) != ESP_OK) return ESP_OK;

    int plant = 0, duration_s = 0;
    json_int(body, "plant", &plant);
    json_int(body, "duration_s", &duration_s);
    free(body);

    if (!watering_start(plant, duration_s)) {
        send_err(req, "Already watering or invalid parameters");
        return ESP_OK;
    }
    send_ok(req);
    return ESP_OK;
}

/* ---- POST /api/stop ---- */

static esp_err_t stop_post(httpd_req_t* req) {
    /* drain any body */
    char buf[8];
    while (httpd_req_recv(req, buf, sizeof(buf)) > 0) {}
    watering_stop();
    send_ok(req);
    return ESP_OK;
}

/* ---- GET /api/schedules ---- */

static esp_err_t schedules_get(httpd_req_t* req) {
    Schedule list[MAX_SCHEDULES];
    int n = scheduler_get_all(list, MAX_SCHEDULES);

    /* ~120 bytes per schedule + brackets */
    int buf_size = n * 120 + 16;
    char* buf = malloc(buf_size);
    if (!buf) { httpd_resp_send_500(req); return ESP_OK; }

    int pos = 0;
    buf[pos++] = '[';
    for (int i = 0; i < n; i++) {
        Schedule* s = &list[i];
        pos += snprintf(buf + pos, buf_size - pos,
                        "%s{\"id\":%d,\"plant\":%d,\"duration_s\":%d,"
                        "\"days\":%d,\"hour\":%d,\"minute\":%d,\"enabled\":%s}",
                        i ? "," : "",
                        s->id, s->plant_idx, s->duration_s,
                        (int)s->days, (int)s->hour, (int)s->minute,
                        s->enabled ? "true" : "false");
    }
    buf[pos++] = ']';
    buf[pos]   = '\0';
    send_json(req, buf);
    free(buf);
    return ESP_OK;
}

/* ---- POST /api/schedules ---- */

static esp_err_t schedules_post(httpd_req_t* req) {
    char* body = NULL;
    if (read_body(req, &body, 256) != ESP_OK) return ESP_OK;

    int plant = 0, duration_s = 0, days = 0, hour = 0, minute = 0;
    json_int(body, "plant",      &plant);
    json_int(body, "duration_s", &duration_s);
    json_int(body, "days",       &days);
    json_int(body, "hour",       &hour);
    json_int(body, "minute",     &minute);
    free(body);

    int id = scheduler_add(plant, duration_s, (uint8_t)days, (uint8_t)hour, (uint8_t)minute);
    if (id < 0) { send_err(req, "Could not add schedule — limit reached or invalid params"); return ESP_OK; }

    char resp[32];
    snprintf(resp, sizeof(resp), "{\"id\":%d}", id);
    send_json(req, resp);
    return ESP_OK;
}

/* ---- DELETE /api/schedules?id=X ---- */

static esp_err_t schedules_delete(httpd_req_t* req) {
    char query[32] = {0};
    httpd_req_get_url_query_str(req, query, sizeof(query));
    char id_str[16] = {0};
    httpd_query_key_value(query, "id", id_str, sizeof(id_str));
    int id = (int)strtol(id_str, NULL, 10);

    if (id <= 0 || !scheduler_remove(id)) {
        send_err(req, "Schedule not found");
        return ESP_OK;
    }
    send_ok(req);
    return ESP_OK;
}

/* ---- GET /api/settings ---- */

static esp_err_t settings_get(httpd_req_t* req) {
    char tz[64] = "UTC0";
    nvs_handle_t h;
    if (nvs_open("settings", NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(tz);
        nvs_get_str(h, "timezone", tz, &len);
        nvs_close(h);
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "{\"timezone\":\"%s\"}", tz);
    send_json(req, buf);
    return ESP_OK;
}

/* ---- POST /api/settings ---- */

static esp_err_t settings_post(httpd_req_t* req) {
    char* body = NULL;
    if (read_body(req, &body, 128) != ESP_OK) return ESP_OK;

    char tz[64];
    if (!json_str(body, "timezone", tz, sizeof(tz))) {
        free(body);
        send_err(req, "Expected timezone field");
        return ESP_OK;
    }
    free(body);

    nvs_handle_t h;
    if (nvs_open("settings", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "timezone", tz);
        nvs_commit(h);
        nvs_close(h);
    }
    send_ok(req);
    return ESP_OK;
}

/* ---- server startup ---- */

void webserver_start(void) {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size       = 8192;
    cfg.max_uri_handlers = 16;

    httpd_handle_t server = NULL;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return;
    }

    static const httpd_uri_t routes[] = {
        { .uri = "/",              .method = HTTP_GET,    .handler = root_handler    },
        { .uri = "/api/status",    .method = HTTP_GET,    .handler = status_get      },
        { .uri = "/api/plants",    .method = HTTP_GET,    .handler = plants_get      },
        { .uri = "/api/plants",    .method = HTTP_POST,   .handler = plants_post     },
        { .uri = "/api/water",     .method = HTTP_POST,   .handler = water_post      },
        { .uri = "/api/stop",      .method = HTTP_POST,   .handler = stop_post       },
        { .uri = "/api/schedules", .method = HTTP_GET,    .handler = schedules_get   },
        { .uri = "/api/schedules", .method = HTTP_POST,   .handler = schedules_post  },
        { .uri = "/api/schedules", .method = HTTP_DELETE, .handler = schedules_delete},
        { .uri = "/api/settings",  .method = HTTP_GET,    .handler = settings_get    },
        { .uri = "/api/settings",  .method = HTTP_POST,   .handler = settings_post   },
    };

    for (int i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        httpd_register_uri_handler(server, &routes[i]);
    }

    ESP_LOGI(TAG, "Webserver started");
}
