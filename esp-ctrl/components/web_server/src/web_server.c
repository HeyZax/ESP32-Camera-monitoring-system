#include "web_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "app_config.h"
#include "camera_client.h"
#include "cJSON.h"
#include "ctrl_wifi.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "log_receiver.h"
#include "storage.h"

static const char *TAG = "web_server";

static httpd_handle_t s_server;

static esp_err_t web_server_send_file(httpd_req_t *req, const char *path, const char *content_type)
{
    FILE *file = fopen(path, "rb");
    char buffer[1024];

    if (file == NULL) {
        ESP_LOGW(TAG, "Static file not found: %s", path);
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
        return ESP_ERR_NOT_FOUND;
    }

    httpd_resp_set_type(req, content_type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    while (!feof(file)) {
        size_t read_size = fread(buffer, 1, sizeof(buffer), file);
        if (read_size == 0) {
            break;
        }

        esp_err_t ret = httpd_resp_send_chunk(req, buffer, read_size);
        if (ret != ESP_OK) {
            fclose(file);
            return ret;
        }
    }

    fclose(file);
    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t web_server_static_handler(httpd_req_t *req)
{
    char path[128];
    const char *content_type = "text/plain";
    struct stat file_stat = {0};

    if (storage_resolve_web_path(req->uri, path, sizeof(path)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Path resolution failed");
        return ESP_FAIL;
    }

    if (stat(path, &file_stat) != 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
        return ESP_ERR_NOT_FOUND;
    }

    if (strstr(path, ".html") != NULL) {
        content_type = "text/html";
    } else if (strstr(path, ".css") != NULL) {
        content_type = "text/css";
    } else if (strstr(path, ".js") != NULL) {
        content_type = "application/javascript";
    }

    return web_server_send_file(req, path, content_type);
}

static esp_err_t web_server_camera_status_handler(httpd_req_t *req)
{
    camera_client_state_t camera_state = {0};
    cJSON *root = NULL;
    cJSON *camera_status_json = NULL;
    char *json_string = NULL;
    int64_t now_ms = esp_timer_get_time() / 1000;
    int64_t last_log_ms = 0;

    if (camera_client_get_state(&camera_state) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "State unavailable");
        return ESP_FAIL;
    }

    last_log_ms = log_receiver_get_last_activity_ms();
    camera_state.online = camera_state.online ||
                          (last_log_ms > 0 && (now_ms - last_log_ms) <= APP_CAMERA_ONLINE_WINDOW_MS);

    root = cJSON_CreateObject();
    if (root == NULL) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON allocation failed");
        return ESP_ERR_NO_MEM;
    }

    cJSON_AddBoolToObject(root, "online", camera_state.online);
    cJSON_AddNumberToObject(root, "station_count", ctrl_wifi_get_station_count());
    cJSON_AddNumberToObject(root, "last_success_ms", (double) camera_state.last_success_ms);
    cJSON_AddNumberToObject(root, "last_status_fetch_ms", (double) camera_state.last_status_fetch_ms);
    cJSON_AddNumberToObject(root, "last_capture_fetch_ms", (double) camera_state.last_capture_fetch_ms);
    cJSON_AddNumberToObject(root, "last_status_http_code", camera_state.last_status_http_code);
    cJSON_AddNumberToObject(root, "last_capture_http_code", camera_state.last_capture_http_code);
    cJSON_AddNumberToObject(root, "last_log_ms", (double) last_log_ms);
    cJSON_AddStringToObject(root, "camera_ip", APP_CAMERA_IP);
    cJSON_AddStringToObject(root, "last_error", camera_state.last_error);

    if (camera_state.has_status_json) {
        camera_status_json = cJSON_Parse(camera_state.status_json);
        if (camera_status_json != NULL) {
            cJSON_AddItemToObject(root, "camera_status", camera_status_json);
        } else {
            cJSON_AddStringToObject(root, "camera_status_raw", camera_state.status_json);
        }
    } else {
        cJSON_AddNullToObject(root, "camera_status");
    }

    json_string = cJSON_PrintUnformatted(root);
    if (json_string == NULL) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON serialization failed");
        return ESP_ERR_NO_MEM;
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t ret = httpd_resp_sendstr(req, json_string);

    cJSON_free(json_string);
    cJSON_Delete(root);
    return ret;
}

static esp_err_t web_server_camera_capture_handler(httpd_req_t *req)
{
    esp_err_t ret = camera_client_stream_capture(req);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Capture proxy failed: %s", esp_err_to_name(ret));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to fetch capture.jpg");
    }
    return ret;
}

static esp_err_t web_server_logs_handler(httpd_req_t *req)
{
    log_receiver_entry_t *logs = calloc(APP_LOG_MAX_ENTRIES, sizeof(log_receiver_entry_t));
    size_t count = 0;
    cJSON *root = cJSON_CreateObject();
    cJSON *items = cJSON_CreateArray();
    char *json_string = NULL;

    if (logs == NULL || root == NULL || items == NULL) {
        free(logs);
        cJSON_Delete(root);
        cJSON_Delete(items);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON allocation failed");
        return ESP_ERR_NO_MEM;
    }

    count = log_receiver_get_entries(logs, APP_LOG_MAX_ENTRIES);

    for (size_t i = 0; i < count; ++i) {
        cJSON *entry = cJSON_CreateObject();
        if (entry == NULL) {
            free(logs);
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON allocation failed");
            return ESP_ERR_NO_MEM;
        }

        cJSON_AddNumberToObject(entry, "timestamp_ms", (double) logs[i].timestamp_ms);
        cJSON_AddStringToObject(entry, "message", logs[i].message);
        cJSON_AddItemToArray(items, entry);
    }

    cJSON_AddNumberToObject(root, "count", count);
    cJSON_AddNumberToObject(root, "last_activity_ms", (double) log_receiver_get_last_activity_ms());
    cJSON_AddItemToObject(root, "logs", items);

    json_string = cJSON_PrintUnformatted(root);
    if (json_string == NULL) {
        free(logs);
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON serialization failed");
        return ESP_ERR_NO_MEM;
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t ret = httpd_resp_sendstr(req, json_string);

    free(logs);
    cJSON_free(json_string);
    cJSON_Delete(root);
    return ret;
}

esp_err_t web_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = APP_HTTPD_STACK_SIZE;

    httpd_uri_t static_routes[] = {
        {
            .uri = "/",
            .method = HTTP_GET,
            .handler = web_server_static_handler,
        },
        {
            .uri = "/index.html",
            .method = HTTP_GET,
            .handler = web_server_static_handler,
        },
        {
            .uri = "/app.css",
            .method = HTTP_GET,
            .handler = web_server_static_handler,
        },
        {
            .uri = "/app.js",
            .method = HTTP_GET,
            .handler = web_server_static_handler,
        },
    };
    httpd_uri_t api_routes[] = {
        {
            .uri = "/api/camera/status",
            .method = HTTP_GET,
            .handler = web_server_camera_status_handler,
        },
        {
            .uri = "/api/camera/capture",
            .method = HTTP_GET,
            .handler = web_server_camera_capture_handler,
        },
        {
            .uri = "/api/logs",
            .method = HTTP_GET,
            .handler = web_server_logs_handler,
        },
    };

    if (!storage_is_ready()) {
        ESP_LOGE(TAG, "SPIFFS is not mounted");
        return ESP_ERR_INVALID_STATE;
    }

    if (httpd_start(&s_server, &config) != ESP_OK) {
        return ESP_FAIL;
    }

    for (size_t i = 0; i < sizeof(api_routes) / sizeof(api_routes[0]); ++i) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(s_server, &api_routes[i]));
    }

    for (size_t i = 0; i < sizeof(static_routes) / sizeof(static_routes[0]); ++i) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(s_server, &static_routes[i]));
    }

    ESP_LOGI(TAG, "HTTP server started");
    return ESP_OK;
}
