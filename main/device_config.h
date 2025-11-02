/*
 * Device Configuration
 * Configure your Zigbee device components here
 */

#pragma once

#include "driver/gpio.h"
#include "zb_component_lib.h"

/* ==================== DEVICE CONFIGURATION ==================== */

/* Zigbee network configuration */
#define ZB_CHANNEL_MASK             ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK
#define ZB_MANUFACTURER_NAME        "AskeKoed"
#define ZB_INSTALL_CODE_POLICY      false

/* Temperature sensor configuration */
#define TEMP_SENSOR_UPDATE_INTERVAL_MS  (30000)  /* Update every 30 seconds */
#define TEMP_SENSOR_MIN_VALUE           (-10)    /* Min temp in °C */
#define TEMP_SENSOR_MAX_VALUE           (80)     /* Max temp in °C */

/* ==================== COMPONENT DEFINITIONS ==================== */

/*
 * Define your components here. Each component will automatically:
 * - Get its own Zigbee endpoint
 * - Be configured in Home Assistant
 * - Have GPIO configured automatically
 *
 * Example formats:
 *
 * Switch/Light:
 *   {COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Living Room Light"}
 *
 * Temperature Sensor:
 *   {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "Room Temperature"}
 *
 * Humidity Sensor:
 *   {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_HUMIDITY, "Room Humidity"}
 *
 * Binary Sensor (door, motion, etc.):
 *   {COMPONENT_DIR_IN, GPIO_NUM_9, COMPONENT_SENSOR_BINARY, "Front Door"}
 *
 * Generic Integer Sensor:
 *   {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_INT, "Custom Value"}
 */

typedef struct {
    zb_component_dir_t dir;
    gpio_num_t gpio;
    zb_component_type_t type;
    const char *name;
} component_config_t;

/* Add or remove components as needed */
static const component_config_t device_components[] = {
    /* Switch on GPIO 2 - Control via Home Assistant */
    {COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Relay Switch"},

    /* Temperature sensor - Reads ESP32 internal temperature */
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "ESP32 Temperature"},
};

#define NUM_COMPONENTS (sizeof(device_components) / sizeof(component_config_t))
