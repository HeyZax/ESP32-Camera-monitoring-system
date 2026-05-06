#include "storage.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "esp_log.h"
#include "esp_spiffs.h"

static const char *TAG = "storage";
static bool s_storage_ready;

esp_err_t storage_mount_spiffs(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = APP_SPIFFS_BASE_PATH,
        .partition_label = APP_SPIFFS_PARTITION_LABEL,
        .max_files = 8,
        .format_if_mount_failed = false,
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount SPIFFS: %s", esp_err_to_name(ret));
        return ret;
    }

    size_t total = 0;
    size_t used = 0;
    ret = esp_spiffs_info(APP_SPIFFS_PARTITION_LABEL, &total, &used);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "SPIFFS mounted: total=%u used=%u", (unsigned) total, (unsigned) used);
    } else {
        ESP_LOGW(TAG, "Failed to query SPIFFS info: %s", esp_err_to_name(ret));
    }

    s_storage_ready = true;
    return ESP_OK;
}

esp_err_t storage_resolve_web_path(const char *uri, char *path_buffer, size_t path_buffer_size)
{
    const char *relative_uri = uri;
    int written = 0;

    if (uri == NULL || path_buffer == NULL || path_buffer_size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    if (strcmp(uri, "/") == 0) {
        relative_uri = "/index.html";
    }

    written = snprintf(path_buffer, path_buffer_size, APP_WEB_ROOT_DIR "%s", relative_uri);
    if (written < 0 || (size_t) written >= path_buffer_size) {
        return ESP_ERR_INVALID_SIZE;
    }

    return ESP_OK;
}

bool storage_is_ready(void)
{
    return s_storage_ready;
}
