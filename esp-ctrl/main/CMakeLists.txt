idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES camera_client ctrl_wifi log_receiver nvs_flash storage web_server)
