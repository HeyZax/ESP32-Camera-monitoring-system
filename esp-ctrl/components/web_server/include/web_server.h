#pragma once

#include "esp_err.h"

/**
 * @brief Start the HTTP server, static file handlers, and REST API endpoints.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t web_server_start(void);
