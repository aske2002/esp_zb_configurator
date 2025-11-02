/*
 * Zigbee Device Application
 * SPDX-License-Identifier: CC0-1.0
 *
 * Configure your device in device_config.h
 */

#include "device_config.h"
#include "esp_log.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/temperature_sensor.h"

static const char *TAG = "ZB_DEVICE";

/* Component handles - indexed by position in device_components[] */
static zb_component_handle_t component_handles[NUM_COMPONENTS];

/* Temperature sensor handle */
static temperature_sensor_handle_t temp_sensor = NULL;

/* ==================== CALLBACK HANDLERS ==================== */

/**
 * @brief Callback when switch state changes from Zigbee
 *
 * This is called when Home Assistant or another Zigbee controller
 * sends an ON/OFF command to the switch.
 */
static void switch_state_changed(zb_component_handle_t handle, bool state, void *user_data)
{
    const char *name = (const char *)user_data;
    ESP_LOGI(TAG, "Switch '%s' changed to: %s", name, state ? "ON" : "OFF");

    /* Add your custom logic here */
    /* For example:
     * - Control external relay
     * - Trigger other actions
     * - Update LEDs
     */
}

/* ==================== TEMPERATURE SENSOR ==================== */

/**
 * @brief Initialize ESP32 internal temperature sensor
 */
static esp_err_t init_temperature_sensor(void)
{
    ESP_LOGI(TAG, "Initializing temperature sensor");

    temperature_sensor_config_t temp_sensor_config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(
        TEMP_SENSOR_MIN_VALUE,
        TEMP_SENSOR_MAX_VALUE
    );

    ESP_RETURN_ON_ERROR(
        temperature_sensor_install(&temp_sensor_config, &temp_sensor),
        TAG, "Failed to install temperature sensor"
    );

    ESP_RETURN_ON_ERROR(
        temperature_sensor_enable(temp_sensor),
        TAG, "Failed to enable temperature sensor"
    );

    ESP_LOGI(TAG, "Temperature sensor initialized");
    return ESP_OK;
}

/**
 * @brief Read current temperature from sensor
 *
 * @param temp_celsius Pointer to store temperature in Celsius
 * @return ESP_OK on success
 */
static esp_err_t read_temperature(float *temp_celsius)
{
    if (!temp_sensor) {
        return ESP_ERR_INVALID_STATE;
    }

    return temperature_sensor_get_celsius(temp_sensor, temp_celsius);
}

/* ==================== SENSOR UPDATE TASK ==================== */

/**
 * @brief Task to periodically update sensor values
 *
 * Reads sensor(s) and reports values to Zigbee coordinator
 */
static void sensor_update_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Sensor update task started");

    /* Find temperature sensor component handle */
    zb_component_handle_t temp_component = NULL;
    for (int i = 0; i < NUM_COMPONENTS; i++) {
        if (device_components[i].type == COMPONENT_SENSOR_TEMP) {
            temp_component = component_handles[i];
            break;
        }
    }

    if (!temp_component) {
        ESP_LOGW(TAG, "No temperature sensor component found, task exiting");
        vTaskDelete(NULL);
        return;
    }

    while (1) {
        float temp_celsius = 0;

        /* Read temperature */
        if (read_temperature(&temp_celsius) == ESP_OK) {
            /* Convert to Zigbee format (0.01°C units) */
            int32_t temp_zigbee = (int32_t)(temp_celsius * 100);

            /* Update Zigbee attribute and report to coordinator */
            esp_err_t err = zb_component_sensor_update(temp_component, temp_zigbee);
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Temperature: %.2f°C (Zigbee value: %ld)",
                         temp_celsius, temp_zigbee);
            } else {
                ESP_LOGW(TAG, "Failed to update temperature sensor: %s",
                         esp_err_to_name(err));
            }
        } else {
            ESP_LOGW(TAG, "Failed to read temperature sensor");
        }

        /* Wait before next update */
        vTaskDelay(pdMS_TO_TICKS(TEMP_SENSOR_UPDATE_INTERVAL_MS));
    }
}

/* ==================== COMPONENT REGISTRATION ==================== */

/**
 * @brief Register all components defined in device_config.h
 */
static void register_components(void)
{
    ESP_LOGI(TAG, "Registering %d component(s)", NUM_COMPONENTS);

    for (int i = 0; i < NUM_COMPONENTS; i++) {
        const component_config_t *cfg = &device_components[i];

        /* Register component */
        component_handles[i] = zb_component_register(
            cfg->dir,
            cfg->gpio,
            cfg->type,
            cfg->name
        );

        if (!component_handles[i]) {
            ESP_LOGE(TAG, "Failed to register component '%s'", cfg->name);
            continue;
        }

        ESP_LOGI(TAG, "✓ Registered: '%s' (GPIO %d, %s)",
                 cfg->name,
                 cfg->gpio,
                 cfg->dir == COMPONENT_DIR_OUT ? "OUTPUT" : "INPUT");

        /* Set callbacks for output components (switches) */
        if (cfg->dir == COMPONENT_DIR_OUT && cfg->type == COMPONENT_SWITCH) {
            zb_component_set_state_callback(
                component_handles[i],
                switch_state_changed,
                (void *)cfg->name  /* Pass component name to callback */
            );
        }
    }

    ESP_LOGI(TAG, "All components registered successfully");
}

/* ==================== MAIN APPLICATION ==================== */

void app_main(void)
{
    ESP_LOGI(TAG, "==============================================");
    ESP_LOGI(TAG, "  Zigbee Device Starting");
    ESP_LOGI(TAG, "  Manufacturer: %s", ZB_MANUFACTURER_NAME);
    ESP_LOGI(TAG, "  Components: %d", NUM_COMPONENTS);
    ESP_LOGI(TAG, "==============================================");

    /* Initialize temperature sensor (if needed) */
    bool has_temp_sensor = false;
    for (int i = 0; i < NUM_COMPONENTS; i++) {
        if (device_components[i].type == COMPONENT_SENSOR_TEMP) {
            has_temp_sensor = true;
            break;
        }
    }

    if (has_temp_sensor) {
        ESP_ERROR_CHECK(init_temperature_sensor());
    }

    /* Configure Zigbee network settings */
    zb_component_config(
        ZB_CHANNEL_MASK,
        ZB_MANUFACTURER_NAME,
        ZB_INSTALL_CODE_POLICY
    );

    /* Initialize component library */
    ESP_ERROR_CHECK(zb_component_lib_init());

    /* Register all components from config */
    register_components();

    /* Start sensor update task if we have sensors */
    if (has_temp_sensor) {
        xTaskCreate(
            sensor_update_task,
            "sensor_update",
            4096,
            NULL,
            5,
            NULL
        );
    }

    ESP_LOGI(TAG, "Starting Zigbee stack...");
    ESP_LOGI(TAG, "Device will now attempt to join the Zigbee network");
    ESP_LOGI(TAG, "Make sure your coordinator is in pairing mode!");

    /* Start Zigbee stack - this does not return */
    zb_component_start();
}
