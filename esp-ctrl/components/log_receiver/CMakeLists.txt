idf_component_register(
    SRCS "src/log_receiver.c"
    INCLUDE_DIRS "include"
    REQUIRES app_config esp_timer freertos lwip
)
