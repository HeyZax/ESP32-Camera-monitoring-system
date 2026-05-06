#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

/**
 * @brief Mount the SPIFFS partition that stores the web UI assets.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t storage_mount_spiffs(void);

/**
 * @brief Resolve an HTTP URI to a file path under the SPIFFS web root.
 *
 * @param uri Incoming request URI.
 * @param path_buffer Output buffer for the resolved absolute path.
 * @param path_buffer_size Size of @p path_buffer in bytes.
 *
 * @return ESP_OK when the path is resolved, ESP_ERR_INVALID_ARG for bad input,
 *         or ESP_ERR_INVALID_SIZE when the output buffer is too small.
 */
esp_err_t storage_resolve_web_path(const char *uri, char *path_buffer, size_t path_buffer_size);

/**
 * @brief Check whether SPIFFS is mounted.
 *
 * @return true when storage_mount_spiffs() succeeded.
 */
bool storage_is_ready(void);
