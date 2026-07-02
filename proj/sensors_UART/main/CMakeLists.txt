idf_component_register(
    SRCS
        "app_main.c"
        "sensors.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_timer
        esp_adc
)
