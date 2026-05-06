idf_component_register(
    SRCS "src/camera_client.c"
    INCLUDE_DIRS "include"
    REQUIRES app_config esp_http_client esp_http_server esp_timer freertos
)
