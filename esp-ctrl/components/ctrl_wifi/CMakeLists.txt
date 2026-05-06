idf_component_register(
    SRCS "src/ctrl_wifi.c"
    INCLUDE_DIRS "include"
    REQUIRES app_config esp_event esp_netif esp_wifi lwip
)
