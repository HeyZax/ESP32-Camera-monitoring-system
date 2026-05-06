#include "camera_client.h"
#include "ctrl_wifi.h"
#include "esp_log.h"
#include "log_receiver.h"
#include "nvs_flash.h"
#include "storage.h"
#include "web_server.h"

static const char *TAG = "main";

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(camera_client_init());
    ESP_ERROR_CHECK(storage_mount_spiffs());
    ESP_ERROR_CHECK(ctrl_wifi_start_softap());
    ESP_ERROR_CHECK(camera_client_start());
    ESP_ERROR_CHECK(log_receiver_start());
    ESP_ERROR_CHECK(web_server_start());

    ESP_LOGI(TAG, "Controller board is ready");
}
