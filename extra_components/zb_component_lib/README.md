# Zigbee Component Library

A simple, high-level library for creating ESP32 Zigbee devices that integrate with Home Assistant and other Zigbee coordinators.

## Features

- **Simple API**: Register components with a single function call
- **Automatic GPIO setup**: No need to manually configure pins
- **Automatic Zigbee endpoint creation**: Each component gets its own endpoint
- **Home Assistant compatible**: Uses standard HA profile device types
- **Multiple component types**: Switches, temperature sensors, humidity sensors, and more

## Quick Start

```c
#include "zb_component_lib.h"

void app_main(void)
{
    // Initialize library
    zb_component_lib_init();

    // Register a light switch on GPIO 2
    zb_component_handle_t light = zb_component_register(
        COMPONENT_DIR_OUT,          // Output device
        GPIO_NUM_2,                 // GPIO pin
        COMPONENT_SWITCH,           // Switch type
        "Living Room Light"         // Friendly name
    );

    // Register a temperature sensor
    zb_component_handle_t temp = zb_component_register(
        COMPONENT_DIR_IN,           // Input (sensor)
        GPIO_NUM_NC,                // No GPIO needed
        COMPONENT_SENSOR_TEMP,      // Temperature sensor
        "Room Temperature"          // Friendly name
    );

    // Start Zigbee stack
    zb_component_start();
}
```

## Component Types

| Type | Description | Zigbee Cluster | Value Format |
|------|-------------|----------------|--------------|
| `COMPONENT_SWITCH` | On/Off switch/light | On/Off | bool |
| `COMPONENT_SENSOR_TEMP` | Temperature sensor | Temperature Measurement | int32_t (0.01°C) |
| `COMPONENT_SENSOR_HUMIDITY` | Humidity sensor | Relative Humidity | int32_t (0.01%) |
| `COMPONENT_SENSOR_INT` | Generic integer sensor | Analog Input | int32_t |
| `COMPONENT_SENSOR_BINARY` | Binary sensor | Analog Input | int32_t (0 or 1) |

## API Reference

### Initialization

```c
esp_err_t zb_component_lib_init(void)
```

Initialize the library. Must be called before registering components.

### Configuration (Optional)

```c
void zb_component_config(
    uint32_t channel_mask,
    const char *manufacturer,
    bool install_code_policy
)
```

Configure Zigbee settings. Call before `zb_component_lib_init()`.

### Component Registration

```c
zb_component_handle_t zb_component_register(
    zb_component_dir_t dir,       // COMPONENT_DIR_IN or COMPONENT_DIR_OUT
    gpio_num_t gpio_num,          // GPIO pin or GPIO_NUM_NC
    zb_component_type_t type,     // Component type
    const char *name              // Friendly name
)
```

Register a component. Returns handle for use with other functions.

### Starting the Stack

```c
void zb_component_start(void)
```

Start Zigbee stack and enter main loop. Does not return.

### Updating Sensors

```c
esp_err_t zb_component_sensor_update(
    zb_component_handle_t handle,
    int32_t value
)
```

Update sensor value and report to coordinator.

**Value formats:**
- Temperature: Value in 0.01°C (e.g., 2150 = 21.50°C)
- Humidity: Value in 0.01% (e.g., 4500 = 45.00%)
- Integer/Binary: Raw value

### State Change Callbacks

```c
typedef void (*zb_component_state_changed_cb_t)(
    zb_component_handle_t handle,
    bool state,
    void *user_data
);

esp_err_t zb_component_set_state_callback(
    zb_component_handle_t handle,
    zb_component_state_changed_cb_t callback,
    void *user_data
)
```

Set callback for when output state changes (triggered by Zigbee commands).

## Complete Example

```c
#include "zb_component_lib.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "MY_APP";
static zb_component_handle_t light;
static zb_component_handle_t temp_sensor;

// Callback when light state changes via Zigbee
static void light_changed(zb_component_handle_t handle, bool state, void *user_data)
{
    ESP_LOGI(TAG, "Light is now %s", state ? "ON" : "OFF");
}

// Task to read and update temperature
static void temp_task(void *pvParameters)
{
    while (1) {
        int temp = 2150;  // Read from actual sensor here
        zb_component_sensor_update(temp_sensor, temp);
        vTaskDelay(pdMS_TO_TICKS(30000));
    }
}

void app_main(void)
{
    zb_component_lib_init();

    light = zb_component_register(COMPONENT_DIR_OUT, GPIO_NUM_2,
                                   COMPONENT_SWITCH, "Light");
    zb_component_set_state_callback(light, light_changed, NULL);

    temp_sensor = zb_component_register(COMPONENT_DIR_IN, GPIO_NUM_NC,
                                        COMPONENT_SENSOR_TEMP, "Temperature");

    xTaskCreate(temp_task, "temp_task", 2048, NULL, 5, NULL);

    zb_component_start();
}
```

## Integration with Home Assistant

After joining the Zigbee network, devices will appear in Home Assistant automatically:

1. Each component becomes a separate entity
2. Switches appear as light/switch controls
3. Sensors show current values with history
4. Names from `zb_component_register()` appear in Home Assistant

## Architecture

- Each component gets a separate Zigbee endpoint (starting from 10)
- Uses Home Automation (HA) profile for maximum compatibility
- End Device (ZED) role with 64-minute aging timeout
- Automatic network steering on startup

## GPIO Behavior

- **Output components**: GPIO configured as output, driven low/high based on state
- **Input components**: GPIO configured as input with pull-up enabled
- **No GPIO** (`GPIO_NUM_NC`): Skip GPIO configuration (for internal sensors)

## Limitations

- Maximum 32 components per device (configurable in source)
- End Device only (not router/coordinator)
- No custom cluster attributes (uses standard HA clusters)
