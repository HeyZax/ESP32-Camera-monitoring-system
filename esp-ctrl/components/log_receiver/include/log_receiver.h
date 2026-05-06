#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    int64_t timestamp_ms;
    char message[161];
} log_receiver_entry_t;

/**
 * @brief Start the UDP listener task for camera logs.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t log_receiver_start(void);

/**
 * @brief Copy the latest log entries into a caller-provided buffer.
 *
 * @param entries Destination array.
 * @param max_entries Maximum number of items that can be written.
 *
 * @return Number of copied log entries.
 */
size_t log_receiver_get_entries(log_receiver_entry_t *entries, size_t max_entries);

/**
 * @brief Return the timestamp of the newest received log line.
 *
 * @return Unix time in milliseconds, or 0 if no logs were received yet.
 */
int64_t log_receiver_get_last_activity_ms(void);
