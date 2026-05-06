#pragma once

#include "esp_err.h"

/**
 * @brief Start the controller SoftAP and configure the static gateway address.
 *
 * @return ESP_OK on success, otherwise an ESP-IDF error code.
 */
esp_err_t ctrl_wifi_start_softap(void);

/**
 * @brief Return the number of currently associated stations.
 *
 * @return Station count tracked from Wi-Fi AP events.
 */
int ctrl_wifi_get_station_count(void);
