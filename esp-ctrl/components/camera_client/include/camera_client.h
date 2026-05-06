#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_http_server.h"

typedef struct {
    bool online;
    bool has_status_json;
    int last_status_http_code;
    int last_capture_http_code;
    int64_t last_success_ms;
    int64_t last_status_fetch_ms;
    int64_t last_capture_fetch_ms;
    char status_json[2048];
    char last_error[128];
} camera_client_state_t;

/**
 * @brief Initialize the camera client state and synchronization primitives.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t camera_client_init(void);

/**
 * @brief Start the background task that periodically refreshes camera status.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t camera_client_start(void);

/**
 * @brief Refresh the cached camera status JSON from /status.json.
 *
 * @param force When false, the function may reuse recent cached data.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code describing the
 *         HTTP or transport failure.
 */
esp_err_t camera_client_refresh_status(bool force);

/**
 * @brief Copy the current cached camera client state.
 *
 * @param out_state Destination structure.
 *
 * @return ESP_OK on success, otherwise ESP_ERR_INVALID_ARG.
 */
esp_err_t camera_client_get_state(camera_client_state_t *out_state);

/**
 * @brief Proxy the camera JPEG stream to an incoming HTTP request.
 *
 * @param req Active HTTP server request context.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code. Failures after
 *         headers are sent may leave the response truncated.
 */
esp_err_t camera_client_stream_capture(httpd_req_t *req);
