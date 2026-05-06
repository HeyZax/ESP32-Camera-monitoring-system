idf_component_register(
    SRCS "src/storage.c"
    INCLUDE_DIRS "include"
    REQUIRES app_config spiffs
)

spiffs_create_partition_image(spiffs ../../spiffs FLASH_IN_PROJECT)
