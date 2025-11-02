/*
 * Simple Zigbee Device API
 * Event-driven component registration and control
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations */
typedef struct zb_device_s* zb_device_t;

/* Component types */
typedef enum {
    ZB_SWITCH,
    ZB_TEMP_SENSOR,
    ZB_HUMIDITY_SENSOR,
    ZB_INT_SENSOR,
    ZB_BINARY_SENSOR,
} zb_device_type_t;

/* Event condition callback - return true if condition is met */
typedef bool (*zb_condition_fn)(int32_t value);

/* Event action callback - called when condition is met */
typedef void (*zb_action_fn)(void);

/**
 * @brief Register a component
 *
 * @param gpio GPIO pin (use -1 for no GPIO)
 * @param type Component type
 * @param name Friendly name (appears in Home Assistant)
 * @return Device handle
 *
 * @example
 *   zb_device_t switch = register_component(2, ZB_SWITCH, "Light");
 *   zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");
 */
zb_device_t register_component(int gpio, zb_device_type_t type, const char *name);

/**
 * @brief Add event listener with condition
 *
 * Triggers action when condition is met.
 *
 * @param device Device to monitor
 * @param condition Function that checks if condition is met (return true to trigger)
 * @param action Function to call when condition is met
 *
 * @example
 *   // Turn off switch when temperature > 50°C
 *   on_event(temp_sensor, is_above(50), turn_off(my_switch));
 */
void on_event(zb_device_t device, zb_condition_fn condition, zb_action_fn action);

/* ==================== CONDITION HELPERS ==================== */

/**
 * @brief Value is greater than threshold
 *
 * @example on_event(temp, is_above(50), ...)
 */
zb_condition_fn is_above(int32_t threshold);

/**
 * @brief Value is less than threshold
 *
 * @example on_event(temp, is_below(10), ...)
 */
zb_condition_fn is_below(int32_t threshold);

/**
 * @brief Value is between min and max
 *
 * @example on_event(temp, is_between(20, 30), ...)
 */
zb_condition_fn is_between(int32_t min, int32_t max);

/**
 * @brief Value equals target
 *
 * @example on_event(sensor, is_equal(1), ...)
 */
zb_condition_fn is_equal(int32_t target);

/**
 * @brief Always true (trigger on any change)
 *
 * @example on_event(sensor, always(), ...)
 */
zb_condition_fn always(void);

/* ==================== ACTION HELPERS ==================== */

/**
 * @brief Turn device on
 *
 * @example on_event(temp, is_above(50), turn_on(fan))
 */
zb_action_fn turn_on(zb_device_t device);

/**
 * @brief Turn device off
 *
 * @example on_event(temp, is_above(50), turn_off(heater))
 */
zb_action_fn turn_off(zb_device_t device);

/**
 * @brief Toggle device state
 *
 * @example on_event(button, always(), toggle(light))
 */
zb_action_fn toggle(zb_device_t device);

/**
 * @brief Log message
 *
 * @example on_event(temp, is_above(50), log_msg("High temp!"))
 */
zb_action_fn log_msg(const char *message);

/* ==================== DEVICE CONTROL ==================== */

/**
 * @brief Manually set device state (for switches)
 */
void set_state(zb_device_t device, bool state);

/**
 * @brief Get current device state (for switches)
 */
bool get_state(zb_device_t device);

/**
 * @brief Update sensor value
 *
 * @param device Sensor device
 * @param value Sensor value (format depends on sensor type)
 *              - Temperature: value in 0.01°C (2150 = 21.50°C)
 *              - Humidity: value in 0.01% (4500 = 45.00%)
 *              - Integer: raw value
 *              - Binary: 0 or 1
 */
void update_sensor(zb_device_t device, int32_t value);

/**
 * @brief Start the Zigbee device
 *
 * Call this after registering all components and setting up events.
 * This function does not return.
 */
void start_zigbee(void);

#ifdef __cplusplus
}
#endif
