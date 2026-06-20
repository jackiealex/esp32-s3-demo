idf_component_register(SRCS "hello_world_main.c"
                       PRIV_REQUIRES spi_flash
                       REQUIRES waveshare__esp32_s3_touch_amoled_1_75
                       INCLUDE_DIRS "")
