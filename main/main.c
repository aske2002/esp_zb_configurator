/*
 * Zigbee Device - Simple Configuration
 *
 * Register components and add event listeners in app_main()
 */

#include "zb_device.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/temperature_sensor.h"

static const char *TAG = "MAIN";

/* Temperature sensor handle */
static temperature_sensor_handle_t temp_sensor_hw = NULL;

/* Task to read temperature sensor */
static void temp_sensor_task(void *pvParameters) {
    zb_device_t temp_sensor = (zb_device_t)pvParameters;

    /* Wait for Zigbee stack to be ready (device to join network) */
    ESP_LOGI(TAG, "Temperature sensor task waiting for Zigbee to join...");
    vTaskDelay(pdMS_TO_TICKS(10000));  /* Wait 10 seconds for network join */

    ESP_LOGI(TAG, "Temperature sensor task starting...");

    while (1) {
        float temp_celsius = 0;

        if (temperature_sensor_get_celsius(temp_sensor_hw, &temp_celsius) == ESP_OK) {
            /* Convert to Zigbee format (0.01°C units) */
            int32_t temp_zigbee = (int32_t)(temp_celsius * 100);

            /* Update sensor - this will also check event conditions */
            update_sensor(temp_sensor, temp_zigbee);

            ESP_LOGI(TAG, "Temperature: %.2f°C", temp_celsius);
        }

        vTaskDelay(pdMS_TO_TICKS(5000));  /* Read every 5 seconds */
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "===================================");
    ESP_LOGI(TAG, "  Zigbee Device Starting");
    ESP_LOGI(TAG, "===================================");

    /* Initialize temperature sensor hardware */
    temperature_sensor_config_t temp_config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    ESP_ERROR_CHECK(temperature_sensor_install(&temp_config, &temp_sensor_hw));
    ESP_ERROR_CHECK(temperature_sensor_enable(temp_sensor_hw));

    /* ==================== REGISTER COMPONENTS ==================== */

    zb_device_t my_switch = register_component(2, ZB_SWITCH, "Relay Switch");
    zb_device_t temp_sensor = register_component(-1, ZB_TEMP_SENSOR, "ESP32 Temperature");

    /* ==================== ADD EVENT LISTENERS ==================== */

    /* Turn off switch when temperature > 50°C (5000 in 0.01°C units) */
    on_event(temp_sensor, is_above(5000), turn_off(my_switch));

    /* Turn on switch when temperature < 20°C (2000 in 0.01°C units) */
    on_event(temp_sensor, is_below(2000), turn_on(my_switch));

    /* Log message when temperature is between 25-30°C */
    on_event(temp_sensor, is_between(2500, 3000), log_msg("Temperature is comfortable!"));

    /* ==================== START SENSOR READING ==================== */

    xTaskCreate(temp_sensor_task, "temp_sensor", 4096, temp_sensor, 5, NULL);

    /* ==================== START ZIGBEE ==================== */

    start_zigbee();  /* This does not return */
}
