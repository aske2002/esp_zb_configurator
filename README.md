# ESP32 Zigbee Component Library

A simple, high-level library for creating ESP32 Zigbee devices that integrate seamlessly with Home Assistant and other Zigbee coordinators.

## Supported Targets

| ESP32 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-S2 | ESP32-S3 |
| ----- | -------- | -------- | -------- | -------- | -------- |
| ✓     | ✓        | ✓        | ✓        | ✓        | ✓        |

## Overview

This project provides a declarative API for building Zigbee devices with minimal code. Simply register your components (switches, sensors, etc.) and the library handles all the Zigbee complexity.

### Example

```c
#include "zb_device.h"

void app_main(void)
{
    // Register components
    zb_device_t switch = register_component(2, ZB_SWITCH, "Light");
    zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");

    // Add event listeners
    on_event(temp, is_above(5000), turn_off(switch));  // Turn off if > 50°C
    on_event(temp, is_below(2000), turn_on(switch));   // Turn on if < 20°C

    // Start Zigbee
    start_zigbee();
}
```

## Features

- **Simple API**: Register components with a single function call
- **Event-driven**: Add event listeners with conditions and actions
- **Automatic GPIO setup**: Library configures pins based on component type
- **Automatic Zigbee endpoint creation**: Each component gets its own endpoint
- **Home Assistant compatible**: Uses standard HA profile device types
- **Multiple component types**: Switches, temperature, humidity, integer, and binary sensors
- **Built-in actions**: `turn_on()`, `turn_off()`, `toggle()`, `log_msg()`
- **Built-in conditions**: `is_above()`, `is_below()`, `is_between()`, `is_equal()`, `always()`

## Hardware Required

By default, ESP32-C6 is recommended as it has native Zigbee support. Other ESP32 variants can use:
- **Two-SoC setup**: ESP32 (WiFi) + ESP32-H2 (Zigbee radio via RCP)
- **Single-SoC**: ESP32-C6 with SW coexistence (WiFi + Zigbee share RF)

For ESP32-C6, no additional hardware is needed - Zigbee radio is built-in.

## Build and Flash

### Prerequisites

Install ESP-IDF v5.0 or later and set up the environment:

```bash
. $HOME/esp/esp-idf/export.sh
```

### Build Steps

```bash
# Set target chip (ESP32-C6 recommended)
idf.py set-target esp32c6

# Build the project
idf.py build

# Flash and monitor
idf.py -p PORT flash monitor
```

To exit the serial monitor, type `Ctrl+]`.

### Erase Flash (Recommended on First Flash)

```bash
idf.py -p PORT erase-flash
```

## Component Library Documentation

Full API documentation is available in:
- **API Reference**: `extra_components/zb_component_lib/README.md`
- **Header File**: `extra_components/zb_component_lib/include/zb_component_lib.h`

### Supported Component Types

| Type | Description | Zigbee Cluster | Home Assistant Entity |
|------|-------------|----------------|----------------------|
| `ZB_SWITCH` | On/Off switch/light | On/Off | Switch/Light |
| `ZB_TEMP_SENSOR` | Temperature sensor | Temperature Measurement | Temperature Sensor |
| `ZB_HUMIDITY_SENSOR` | Humidity sensor | Relative Humidity | Humidity Sensor |
| `ZB_INT_SENSOR` | Generic integer sensor | Analog Input | Sensor |
| `ZB_BINARY_SENSOR` | Binary sensor | Analog Input | Binary Sensor |

### API Functions

```c
// Register a component
zb_device_t register_component(int gpio, zb_device_type_t type, const char *name);

// Add event listener
void on_event(zb_device_t device, zb_condition_fn condition, zb_action_fn action);

// Conditions
zb_condition_fn is_above(int32_t threshold);
zb_condition_fn is_below(int32_t threshold);
zb_condition_fn is_between(int32_t min, int32_t max);
zb_condition_fn is_equal(int32_t target);
zb_condition_fn always(void);

// Actions
zb_action_fn turn_on(zb_device_t device);
zb_action_fn turn_off(zb_device_t device);
zb_action_fn toggle(zb_device_t device);
zb_action_fn log_msg(const char *message);

// Manual control
void set_state(zb_device_t device, bool state);
bool get_state(zb_device_t device);
void update_sensor(zb_device_t device, int32_t value);

// Start Zigbee (does not return)
void start_zigbee(void);
```

**Complete usage guide**: See `main/USAGE.md`

## Example Output

When the device starts, you'll see:

```
I (519) ZB_COMPONENT_LIB: Initializing Zigbee Component Library
I (529) ZB_COMPONENT_LIB: Registered component 'Living Room Light' (endpoint 10, GPIO 2, type 0, dir 1)
I (539) ZB_COMPONENT_LIB: Registered component 'Temperature' (endpoint 11, GPIO -1, type 2, dir 0)
I (549) ZB_COMPONENT_LIB: Starting Zigbee stack with 2 component(s)
I (5729) ZB_COMPONENT_LIB: Joined network successfully (PAN ID: 0xb8e9, Channel:13)
```

## Integration with Home Assistant

After the device joins your Zigbee network:

1. Each component appears as a separate entity in Home Assistant
2. Switches show as controllable light/switch entities
3. Sensors display current values with history graphs
4. Entity names match the names you provided in `zb_component_register()`

No custom configuration required - the library uses standard Home Automation profile clusters.

## Project Structure

```
├── main/
│   └── example_app.c              # Example application
├── extra_components/
│   └── zb_component_lib/          # Component library
│       ├── include/
│       │   └── zb_component_lib.h # Public API
│       ├── src/
│       │   └── zb_component_lib.c # Implementation
│       └── README.md              # Full documentation
├── managed_components/            # Auto-downloaded dependencies
│   ├── espressif__esp-zboss-lib/
│   └── espressif__esp-zigbee-lib/
├── partitions.csv                 # Flash partition layout
└── sdkconfig.defaults            # Default configuration
```

## Configuration

### Zigbee Settings

Optional: Call `zb_component_config()` before `zb_component_lib_init()` to customize:

```c
zb_component_config(
    ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK,  // Channel mask
    "MyManufacturer",                       // Manufacturer name
    false                                   // Install code policy
);
```

### GPIO Behavior

- **Output components** (`COMPONENT_DIR_OUT`): GPIO configured as output, driven low/high
- **Input components** (`COMPONENT_DIR_IN`): GPIO configured as input with pull-up
- **No GPIO** (`GPIO_NUM_NC`): Skip GPIO configuration (for internal/I2C sensors)

## Troubleshooting

### Build Errors

If you encounter build errors:

```bash
idf.py fullclean
idf.py reconfigure
idf.py build
```

### Component Not Found

Ensure managed components are present:

```bash
ls managed_components/
# Should show: espressif__esp-zboss-lib and espressif__esp-zigbee-lib
```

They should auto-download on first build.

### Device Not Joining Network

1. Ensure your Zigbee coordinator is in pairing mode
2. Check that `CONFIG_ZB_ENABLED=y` in sdkconfig
3. Try erasing flash: `idf.py -p PORT erase-flash`
4. Monitor logs: `idf.py -p PORT monitor`

### Port Issues

List available ports:

```bash
# macOS/Linux
ls /dev/tty.* /dev/ttyUSB*
```

## Resources

- **ESP Zigbee SDK Documentation**: https://docs.espressif.com/projects/esp-zigbee-sdk
- **ESP Zigbee SDK Repository**: https://github.com/espressif/esp-zigbee-sdk
- **ESP-IDF Documentation**: https://docs.espressif.com/projects/esp-idf

## License

This example code is in the Public Domain (or CC0 licensed, at your option).

Unless required by applicable law or agreed to in writing, this software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
