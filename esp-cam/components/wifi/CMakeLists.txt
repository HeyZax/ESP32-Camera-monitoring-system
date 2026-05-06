idf_component_register(SRCS "wifi.c"
                    INCLUDE_DIRS "include"
                    REQUIRES camera esp_event esp_http_server esp_netif esp_timer esp_wifi freertos heap log lwip)
