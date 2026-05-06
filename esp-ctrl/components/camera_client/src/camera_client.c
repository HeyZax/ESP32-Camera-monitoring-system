#include "camera_client.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "camera_client";

typedef struct {
    camera_client_state_t state;
    SemaphoreHandle_t state_mutex;
    SemaphoreHandle_t request_mutex;
    bool poll_task_started;
} camera_client_context_t;

static camera_client_context_t s_camera_ctx;

static void camera_client_poll_task(void *arg)
{
    (void) arg;

    vTaskDelay(pdMS_TO_TICKS(1000));

    while (true) {
        if (camera_client_refresh_status(true) != ESP_OK) {
            ESP_LOGW(TAG, "Background refresh of /status.json failed");
        }
        vTaskDelay(pdMS_TO_TICKS(APP_CAMERA_STATUS_POLL_MS));
    }
}

static void camera_client_set_error_locked(const char *message, esp_err_t err)
{
    if (message == NULL) {
        s_camera_ctx.state.last_error[0] = '\0';
    } else if (err == ESP_OK) {
        strlcpy(s_camera_ctx.state.last_error, message, sizeof(s_camera_ctx.state.last_error));
    } else {
        snprintf(s_camera_ctx.state.last_error,
                 sizeof(s_camera_ctx.state.last_error),
                 "%s: %s",
                 message,
                 esp_err_to_name(err));
    }
}

static void camera_client_mark_status_result(bool success, int http_code, const char *payload)
{
    const int64_t now_ms = esp_timer_get_time() / 1000;

    xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
    s_camera_ctx.state.last_status_fetch_ms = now_ms;
    s_camera_ctx.state.last_status_http_code = http_code;
    if (success && payload != NULL) {
        s_camera_ctx.state.last_success_ms = now_ms;
        s_camera_ctx.state.online = true;
        s_camera_ctx.state.has_status_json = true;
        strlcpy(s_camera_ctx.state.status_json, payload, sizeof(s_camera_ctx.state.status_json));
        camera_client_set_error_locked(NULL, ESP_OK);
    } else if ((now_ms - s_camera_ctx.state.last_success_ms) > APP_CAMERA_ONLINE_WINDOW_MS) {
        s_camera_ctx.state.online = false;
    }
    xSemaphoreGive(s_camera_ctx.state_mutex);
}

static void camera_client_mark_capture_result(bool success, int http_code, esp_err_t err)
{
    const int64_t now_ms = esp_timer_get_time() / 1000;

    xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
    s_camera_ctx.state.last_capture_fetch_ms = now_ms;
    s_camera_ctx.state.last_capture_http_code = http_code;
    if (success) {
        s_camera_ctx.state.last_success_ms = now_ms;
        s_camera_ctx.state.online = true;
        camera_client_set_error_locked(NULL, ESP_OK);
    } else if ((now_ms - s_camera_ctx.state.last_success_ms) > APP_CAMERA_ONLINE_WINDOW_MS) {
        s_camera_ctx.state.online = false;
        camera_client_set_error_locked("Capture failed", err);
    }
    xSemaphoreGive(s_camera_ctx.state_mutex);
}

esp_err_t camera_client_init(void)
{
    s_camera_ctx.state_mutex = xSemaphoreCreateMutex();
    s_camera_ctx.request_mutex = xSemaphoreCreateMutex();
    if (s_camera_ctx.state_mutex == NULL || s_camera_ctx.request_mutex == NULL) {
        if (s_camera_ctx.state_mutex != NULL) {
            vSemaphoreDelete(s_camera_ctx.state_mutex);
            s_camera_ctx.state_mutex = NULL;
        }
        if (s_camera_ctx.request_mutex != NULL) {
            vSemaphoreDelete(s_camera_ctx.request_mutex);
            s_camera_ctx.request_mutex = NULL;
        }
        return ESP_ERR_NO_MEM;
    }

    memset(&s_camera_ctx.state, 0, sizeof(s_camera_ctx.state));

    xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
    strlcpy(s_camera_ctx.state.last_error, "No camera activity yet", sizeof(s_camera_ctx.state.last_error));
    xSemaphoreGive(s_camera_ctx.state_mutex);

    return ESP_OK;
}

esp_err_t camera_client_start(void)
{
    if (s_camera_ctx.poll_task_started) {
        return ESP_OK;
    }

    if (xTaskCreate(camera_client_poll_task,
                    "camera_poll",
                    APP_CAMERA_POLL_STACK_SIZE,
                    NULL,
                    4,
                    NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    s_camera_ctx.poll_task_started = true;
    return ESP_OK;
}

esp_err_t camera_client_refresh_status(bool force)
{
    esp_http_client_config_t config = {
        .url = APP_CAMERA_STATUS_URL,
        .method = HTTP_METHOD_GET,
        .timeout_ms = APP_HTTP_CLIENT_TIMEOUT_MS,
    };
    esp_http_client_handle_t client = NULL;
    char *payload = NULL;
    int total_read = 0;
    int http_code = 0;
    int64_t now_ms = esp_timer_get_time() / 1000;
    esp_err_t ret = ESP_OK;

    if (!force) {
        camera_client_state_t cached = {0};
        ESP_ERROR_CHECK(camera_client_get_state(&cached));
        if (cached.has_status_json && (now_ms - cached.last_status_fetch_ms) < APP_STATUS_CACHE_MS) {
            return ESP_OK;
        }
    }

    payload = calloc(1, APP_CAMERA_STATUS_MAX_LEN);
    if (payload == NULL) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Failed to allocate status buffer", ESP_ERR_NO_MEM);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        return ESP_ERR_NO_MEM;
    }

    client = esp_http_client_init(&config);
    if (client == NULL) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Failed to allocate HTTP client", ESP_ERR_NO_MEM);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        free(payload);
        return ESP_ERR_NO_MEM;
    }

    xSemaphoreTake(s_camera_ctx.request_mutex, portMAX_DELAY);

    ret = esp_http_client_open(client, 0);
    if (ret != ESP_OK) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Failed to open /status.json", ret);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        free(payload);
        camera_client_mark_status_result(false, 0, NULL);
        return ret;
    }

    if (esp_http_client_fetch_headers(client) < 0) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Failed to fetch camera headers", ESP_FAIL);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        free(payload);
        camera_client_mark_status_result(false, 0, NULL);
        return ESP_FAIL;
    }

    http_code = esp_http_client_get_status_code(client);
    if (http_code != 200) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Camera returned non-200 status", ESP_FAIL);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        free(payload);
        camera_client_mark_status_result(false, http_code, NULL);
        return ESP_FAIL;
    }

    while (total_read < (int) sizeof(payload) - 1) {
        int bytes_read = esp_http_client_read(client,
                                              payload + total_read,
                                              (APP_CAMERA_STATUS_MAX_LEN - 1) - total_read);
        if (bytes_read < 0) {
            xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
            camera_client_set_error_locked("Failed to read /status.json body", ESP_FAIL);
            xSemaphoreGive(s_camera_ctx.state_mutex);
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            xSemaphoreGive(s_camera_ctx.request_mutex);
            free(payload);
            camera_client_mark_status_result(false, http_code, NULL);
            return ESP_FAIL;
        }

        if (bytes_read == 0) {
            break;
        }

        total_read += bytes_read;
    }

    payload[total_read] = '\0';
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    xSemaphoreGive(s_camera_ctx.request_mutex);

    if (total_read == 0) {
        xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
        camera_client_set_error_locked("Camera returned empty status payload", ESP_FAIL);
        xSemaphoreGive(s_camera_ctx.state_mutex);
        free(payload);
        camera_client_mark_status_result(false, http_code, NULL);
        return ESP_FAIL;
    }

    camera_client_mark_status_result(true, http_code, payload);
    free(payload);
    ESP_LOGI(TAG, "Refreshed camera status (%d bytes)", total_read);
    return ESP_OK;
}

esp_err_t camera_client_get_state(camera_client_state_t *out_state)
{
    if (out_state == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_camera_ctx.state_mutex, portMAX_DELAY);
    *out_state = s_camera_ctx.state;
    xSemaphoreGive(s_camera_ctx.state_mutex);

    return ESP_OK;
}

esp_err_t camera_client_stream_capture(httpd_req_t *req)
{
    esp_http_client_config_t config = {
        .url = APP_CAMERA_CAPTURE_URL,
        .method = HTTP_METHOD_GET,
        .timeout_ms = APP_HTTP_CAPTURE_TIMEOUT_MS,
    };
    esp_http_client_handle_t client = NULL;
    char chunk[APP_HTTP_STREAM_CHUNK_SIZE];
    esp_err_t ret = ESP_OK;
    int http_code = 0;

    if (req == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }

    xSemaphoreTake(s_camera_ctx.request_mutex, portMAX_DELAY);

    ret = esp_http_client_open(client, 0);
    if (ret != ESP_OK) {
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        camera_client_mark_capture_result(false, 0, ret);
        return ret;
    }

    if (esp_http_client_fetch_headers(client) < 0) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        camera_client_mark_capture_result(false, 0, ESP_FAIL);
        return ESP_FAIL;
    }

    http_code = esp_http_client_get_status_code(client);
    if (http_code != 200) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        xSemaphoreGive(s_camera_ctx.request_mutex);
        camera_client_mark_capture_result(false, http_code, ESP_FAIL);
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    while (true) {
        int bytes_read = esp_http_client_read(client, chunk, sizeof(chunk));
        if (bytes_read < 0) {
            ret = ESP_FAIL;
            break;
        }

        if (bytes_read == 0) {
            break;
        }

        ret = httpd_resp_send_chunk(req, chunk, (size_t) bytes_read);
        if (ret != ESP_OK) {
            break;
        }
    }

    if (ret == ESP_OK) {
        ret = httpd_resp_send_chunk(req, NULL, 0);
    }

    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    xSemaphoreGive(s_camera_ctx.request_mutex);
    camera_client_mark_capture_result(ret == ESP_OK, http_code, ret);

    return ret;
}
