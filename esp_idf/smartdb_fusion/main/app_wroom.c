#include "board_config.h"
#include "device_settings.h"
#include "serial_setup.h"
#include "system_control.h"
#include "network.h"
#include "telemetry.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* WROOM has no PSRAM: use the same sensor/control tasks without image buffers. */
static cJSON *snapshot_json(void) {
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return NULL;
    }
    cJSON_AddStringToObject(root, "board", SMARTDB_BOARD_NAME);
    cJSON_AddBoolToObject(root, "ready", false);
    cJSON_AddBoolToObject(root, "synthetic", false);
    cJSON_AddBoolToObject(root, "fusion_available", false);
    cJSON_AddStringToObject(root, "reason", "Image fusion unavailable on WROOM; sensing active");
    cJSON_AddStringToObject(root, "installation_id", device_settings()->installation_id);
    cJSON_AddNumberToObject(root, "uptime_ms", esp_timer_get_time() / 1000);
    system_add_status(root);
    return root;
}

static char *telemetry_payload(void) {
    static uint64_t boot_nonce;
    static uint32_t sequence;
    if (!boot_nonce) {
        esp_fill_random(&boot_nonce, sizeof(boot_nonce));
    }
    cJSON *root = snapshot_json();
    if (!root) {
        return NULL;
    }
    /* The cloud contract permits omitted vision when no image pipeline exists. */
    char id[48];
    snprintf(id, sizeof(id), "%016llx:%lu", (unsigned long long)boot_nonce,
             (unsigned long)++sequence);
    cJSON_AddStringToObject(root, "sample_id", id);
    cJSON_AddNullToObject(root, "voltage");
    cJSON_AddNullToObject(root, "power");
    time_t now = time(NULL);
    struct tm utc;
    char iso[32];
    if (now >= 1704067200 && gmtime_r(&now, &utc) &&
        strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%SZ", &utc)) {
        cJSON_AddStringToObject(root, "timestamp", iso);
        cJSON_AddStringToObject(root, "time_quality", "synced");
    } else {
        cJSON_AddNullToObject(root, "timestamp");
        cJSON_AddStringToObject(root, "time_quality", "unknown");
    }
    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return json;
}

static esp_err_t status(httpd_req_t *req) {
    if (!request_authorized(req)) {
        return ESP_OK;
    }
    cJSON *root = snapshot_json();
    if (!root) {
        return ESP_ERR_NO_MEM;
    }
    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t err = httpd_resp_sendstr(req, json);
    free(json);
    return err;
}

static esp_err_t page(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req,
        "<!doctype html><meta name='viewport' content='width=device-width'>"
        "<title>SmartDB sensors</title><h1>SmartDB sensors</h1>"
        "<label>API token <input id='token' type='password' autocomplete='off'></label> "
        "<button id='start'>Connect</button><pre id='details'>Disconnected</pre>"
        "<script>let active=false;document.getElementById('start').onclick=()=>{"
        "if(!active){active=true;tick()}};async function tick(){try{"
        "let r=await fetch('/status',{headers:{Authorization:'Bearer '+"
        "document.getElementById('token').value},cache:'no-store'});"
        "if(!r.ok)throw Error('Status '+r.status);"
        "document.getElementById('details').textContent=JSON.stringify(await r.json(),null,2);"
        "}catch(e){document.getElementById('details').textContent=e.message}"
        "setTimeout(tick,1000)}</script>");
}

static void network_task(void *arg) {
    (void)arg;
    if (network_start() == ESP_OK) {
        httpd_handle_t server = web_server_start();
        const httpd_uri_t routes[] = {
            {.uri = "/", .method = HTTP_GET, .handler = page},
            {.uri = "/status", .method = HTTP_GET, .handler = status},
            {.uri = "/config", .method = HTTP_GET, .handler = system_config_get},
            {.uri = "/config", .method = HTTP_PUT, .handler = system_config_set},
            {.uri = "/relay/open", .method = HTTP_POST, .handler = system_open}
        };
        for (unsigned i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
            ESP_ERROR_CHECK(httpd_register_uri_handler(server, &routes[i]));
        }
        telemetry_start(telemetry_payload, NULL);
    } else {
        ESP_LOGW("network", "Wi-Fi unavailable; USB status and local sensing remain active");
    }
    vTaskDelete(NULL);
}

void app_main(void) {
    ESP_LOGI("smartdb", "%s: SCT + thermal controller; image fusion disabled (no PSRAM)",
             SMARTDB_BOARD_NAME);
    ESP_ERROR_CHECK(system_start());
    ESP_ERROR_CHECK(device_settings_init());
    ESP_ERROR_CHECK(serial_setup_start());
    if (xTaskCreatePinnedToCore(network_task, "network_start", 8192, NULL, 3, NULL, 0) != pdPASS) {
        ESP_LOGE("network", "Network task allocation failed; local sensing remains active");
    }
}
