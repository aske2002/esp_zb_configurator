idf_component_register(
    SRCS "src/zb_component_lib.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio espressif__esp-zigbee-lib espressif__esp-zboss-lib
    PRIV_REQUIRES nvs_flash ieee802154 esp_netif log freertos
)
