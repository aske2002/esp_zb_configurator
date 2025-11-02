/*
 * Zigbee Component Library
 * SPDX-License-Identifier: CC0-1.0
 *
 * Simple component registration system for ESP32 Zigbee devices
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_zigbee_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Component types */
typedef enum {
    COMPONENT_SWITCH,              /* On/Off switch/light */
    COMPONENT_SENSOR_INT,          /* Integer sensor (generic) */
    COMPONENT_SENSOR_TEMP,         /* Temperature sensor (°C * 100) */
    COMPONENT_SENSOR_HUMIDITY,     /* Humidity sensor (% * 100) */
    COMPONENT_SENSOR_BINARY,       /* Binary sensor (on/off, open/closed) */
} zb_component_type_t;

/* Component direction */
typedef enum {
    COMPONENT_DIR_IN,              /* Input (sensor) */
    COMPONENT_DIR_OUT,             /* Output (actuator) */
} zb_component_dir_t;

/* Component handle (opaque) */
typedef struct zb_component_s* zb_component_handle_t;

/**
 * @brief Initialize the Zigbee component library
 *
 * Must be called before registering any components.
 * Initializes the Zigbee stack and prepares for component registration.
 *
 * @return ESP_OK on success
 */
esp_err_t zb_component_lib_init(void);

/**
 * @brief Register a new component
 *
 * Automatically configures GPIO (if applicable) and creates Zigbee endpoint.
 * Each component gets its own endpoint starting from 10.
 *
 * @param dir Component direction (IN for sensors, OUT for actuators)
 * @param gpio_num GPIO pin number (use GPIO_NUM_NC if not GPIO-based)
 * @param type Component type (switch, sensor, etc.)
 * @param name Friendly name for the component (used in Zigbee attributes)
 * @return Component handle on success, NULL on failure
 */
zb_component_handle_t zb_component_register(
    zb_component_dir_t dir,
    gpio_num_t gpio_num,
    zb_component_type_t type,
    const char *name
);

/**
 * @brief Start the Zigbee stack and enter main loop
 *
 * Call this after registering all components.
 * This function does not return.
 */
void zb_component_start(void);

/**
 * @brief Update a sensor component value
 *
 * For sensor components, updates the value and reports to Zigbee coordinator.
 *
 * @param handle Component handle from registration
 * @param value New sensor value (interpretation depends on component type)
 * @return ESP_OK on success
 */
esp_err_t zb_component_sensor_update(zb_component_handle_t handle, int32_t value);

/**
 * @brief Get the current state of a switch/output component
 *
 * @param handle Component handle from registration
 * @param state Pointer to store the current state (true=on, false=off)
 * @return ESP_OK on success
 */
esp_err_t zb_component_get_state(zb_component_handle_t handle, bool *state);

/**
 * @brief Set callback for when a component state changes
 *
 * For output components (switches), this callback is triggered when
 * Zigbee commands change the state.
 *
 * @param handle Component handle from registration
 * @param callback Function to call when state changes (receives new state)
 * @param user_data User data passed to callback
 * @return ESP_OK on success
 */
typedef void (*zb_component_state_changed_cb_t)(zb_component_handle_t handle, bool state, void *user_data);
esp_err_t zb_component_set_state_callback(
    zb_component_handle_t handle,
    zb_component_state_changed_cb_t callback,
    void *user_data
);

/**
 * @brief Configure Zigbee network settings
 *
 * Optional: Call before zb_component_lib_init() to customize network settings.
 * If not called, defaults are used.
 *
 * @param channel_mask Channel mask (default: ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK)
 * @param manufacturer Manufacturer name (default: "AskeKoed")
 * @param install_code_policy Enable install code policy (default: false)
 */
void zb_component_config(uint32_t channel_mask, const char *manufacturer, bool install_code_policy);

#ifdef __cplusplus
}
#endif
