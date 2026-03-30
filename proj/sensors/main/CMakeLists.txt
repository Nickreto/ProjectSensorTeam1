idf_component_register(
    SRCS
        "app_main.c"
        "mqtt_manager.c"
        "network.c"
        "sensors.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp-tls
        esp_event
        nvs_flash
        esp_eth
        esp_netif
    EMBED_TXTFILES
        "mosquitto.org.crt"
)