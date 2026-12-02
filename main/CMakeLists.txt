idf_component_register(SRCS "main.c" "settings.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES emu pcw nvs_flash esp_psram)
