idf_component_register(
    SRCS "main.c" "zb_device.c"
    REQUIRES zb_component_lib
    PRIV_REQUIRES ieee802154 esp_driver_usb_serial_jtag esp_coex esp_netif
                  vfs esp_wifi nvs_flash esp_driver_uart esp_driver_gpio
                  driver  # For temperature_sensor.h
    INCLUDE_DIRS "."
)
