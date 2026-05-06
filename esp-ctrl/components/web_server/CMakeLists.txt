idf_component_register(
    SRCS "src/web_server.c"
    INCLUDE_DIRS "include"
    REQUIRES app_config camera_client ctrl_wifi esp_http_server esp_timer json log_receiver storage
)
