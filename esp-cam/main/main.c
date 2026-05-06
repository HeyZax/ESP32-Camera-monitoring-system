#include "esp_log.h"
#include "nvs_flash.h"

#include "camera.h"
#include "wifi.h"

static const char *TAG = "main";

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

void app_main(void)
{
    ESP_ERROR_CHECK(init_nvs());
    ESP_ERROR_CHECK(wifi_start());
    
    esp_err_t camera_err = camera_init();
    if (camera_err != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed, status endpoint remains available: %s", esp_err_to_name(camera_err));
    }

    ESP_LOGI(TAG, "System ready");
}
