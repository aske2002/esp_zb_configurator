# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an ESP-IDF Zigbee project for ESP32 devices. The project name is **GardinESP32_V2** and supports ESP32-C6 and other ESP32 variants with Zigbee capabilities.

The project includes:
1. **Zigbee Component Library** (`extra_components/zb_component_lib/`) - A high-level library for easily creating multi-sensor/actuator Zigbee devices with simple API
2. **Legacy implementations** - Original window covering (curtain) controller examples for reference

**The component library is the recommended approach** for new devices as it provides a simple, declarative API for registering switches, sensors, and other components.

## Quick Start

To configure a new device:
1. Edit `main/device_config.h` to define your components
2. Build and flash: `idf.py build flash monitor`
3. Pair with Home Assistant

See `QUICKSTART.md` for detailed examples.

## Build System and Commands

This project uses ESP-IDF's build system. Key commands:

### Setup and Configuration
```bash
# Set the target chip (ESP32-C6 is default)
idf.py set-target esp32c6

# Configure project (opens menuconfig)
idf.py menuconfig

# Erase flash (recommended before first flash or when switching projects)
idf.py -p PORT erase-flash
```

### Building and Flashing
```bash
# Build the project
idf.py build

# Flash and monitor
idf.py -p PORT flash monitor

# Flash only
idf.py -p PORT flash

# Monitor only (exit with Ctrl+])
idf.py -p PORT monitor
```

### Development Utilities
```bash
# Clean build artifacts
idf.py fullclean

# View size information
idf.py size

# View partition table
idf.py partition-table
```

## Architecture

### Component Library (Recommended)

The **Zigbee Component Library** (`extra_components/zb_component_lib/`) provides a high-level API for creating Zigbee devices. See full documentation in `extra_components/zb_component_lib/README.md`.

**Quick Example:**
```c
void app_main(void) {
    zb_component_lib_init();

    // Register components with simple API
    zb_component_register(COMPONENT_DIR_OUT, GPIO_NUM_2,
                         COMPONENT_SWITCH, "Living Room Light");
    zb_component_register(COMPONENT_DIR_IN, GPIO_NUM_NC,
                         COMPONENT_SENSOR_TEMP, "Temperature");

    zb_component_start();  // Start Zigbee stack
}
```

**Key Features:**
- Each component gets a separate Zigbee endpoint (starting from 10)
- Automatic GPIO configuration based on direction (IN/OUT)
- Automatic Zigbee cluster creation (On/Off, Temperature, Humidity, etc.)
- State change callbacks for output components
- Sensor value updates with automatic reporting

**Supported Component Types:**
- `COMPONENT_SWITCH`: On/Off switch/light (HA On/Off cluster)
- `COMPONENT_SENSOR_TEMP`: Temperature sensor (HA Temperature Measurement cluster, values in 0.01°C)
- `COMPONENT_SENSOR_HUMIDITY`: Humidity sensor (HA Humidity Measurement cluster, values in 0.01%)
- `COMPONENT_SENSOR_INT`: Generic integer sensor (Analog Input cluster)
- `COMPONENT_SENSOR_BINARY`: Binary sensor (Analog Input cluster, 0 or 1)

**Implementation Files:**
- `include/zb_component_lib.h`: Public API
- `src/zb_component_lib.c`: Core implementation (~600 lines)
- `main/example_app.c`: Example application using the library

### Core Components

**Main Application** (`main/`):
- `example_app.c`: Example application demonstrating the component library
  - Shows how to register switches and sensors
  - Includes sensor update task example
  - Demonstrates state change callbacks

**Component Library** (`extra_components/zb_component_lib/`):
- `include/zb_component_lib.h`: Public API header
- `src/zb_component_lib.c`: Core implementation
- `idf_component.yml`: Component dependencies
- `README.md`: Detailed API documentation

**Managed Dependencies** (`managed_components/`):
- `espressif__esp-zboss-lib`: Zigbee ZBOSS stack (~1.6.0)
- `espressif__esp-zigbee-lib`: ESP Zigbee library (~1.6.0)

**Dependencies**:
- Requires ESP-IDF >= 5.0.0
- Uses IDF component manager for Zigbee libraries

### Component Library Architecture

**Registration Flow:**
1. Call `zb_component_lib_init()` - Initializes NVS and library state
2. Call `zb_component_register()` for each component - Stores component config, auto-configures GPIO
3. Call `zb_component_start()` - Creates Zigbee task, builds endpoints, starts stack

**Runtime Flow:**
1. Library creates one endpoint per component (starting at endpoint 10)
2. Each endpoint gets appropriate clusters based on component type
3. Zigbee action handler routes commands to correct component
4. State changes trigger user callbacks if registered
5. Sensor updates automatically report to coordinator

**Internal Structure:**
- Max 32 components (configurable via `MAX_COMPONENTS` in source)
- Components stored in static array with metadata (endpoint, GPIO, type, callbacks)
- Single Zigbee action handler dispatches to component-specific handlers
- Automatic cluster creation based on component type (On/Off, Temperature, etc.)

## Hardware Configuration

### GPIO Configuration
The library automatically configures GPIO pins based on component direction:
- **Output components**: Set as `GPIO_MODE_OUTPUT`, driven low/high
- **Input components**: Set as `GPIO_MODE_INPUT` with pull-up enabled
- **No GPIO** (`GPIO_NUM_NC`): GPIO configuration skipped (for I2C/internal sensors)

### Partition Table
Custom partition layout in `partitions.csv`:
- NVS: 0x9000, 24KB (Zigbee persistent storage)
- PHY Init: 0xf000, 4KB
- Factory App: 0x10000, 1400KB (Main application)
- zb_storage: 0x16e000, 16KB (Zigbee stack data)
- zb_fct: 0x172000, 1KB (Zigbee factory config)
- rcp_fw: 0x173000, 500KB (Reserved for RCP firmware if using two-SoC setup)

## Project Configuration

**Target Platform**: ESP32-C6 (default, via `.vscode/settings.json`)

**Key sdkconfig Settings**:
- `CONFIG_ZB_ENABLED=y`: Zigbee support enabled
- `CONFIG_ZB_ZCZR=y`: Zigbee coordinator/router/end-device
- mbedTLS configured for Zigbee security (CMAC, DTLS, ECJPAKE)
- Hardware crypto disabled for compatibility

## Development Environment

**Supported IDEs**:
- VS Code with ESP-IDF extension (configuration in `.vscode/`)
- Dev Container support (`.devcontainer/`) with ESP-IDF QEMU setup
- clangd language server configured (`.clangd`)

**VS Code Configuration**:
- ESP-IDF path: Configured in `.vscode/settings.json`
- Default target: esp32c6
- Default port: `/dev/tty.usbmodem1401` (macOS)
- OpenOCD config: `board/esp32c6-builtin.cfg`

## Component Library Patterns

### Adding a New Component Type

To add a new component type (e.g., dimmer, color light):

1. **Add enum to header** (`zb_component_lib.h`):
   ```c
   typedef enum {
       ...
       COMPONENT_DIMMER,  // New type
   } zb_component_type_t;
   ```

2. **Add cluster creation** in `create_clusters_for_component()`:
   ```c
   case COMPONENT_DIMMER:
       esp_zb_level_cluster_cfg_t level_cfg = {...};
       esp_zb_cluster_list_add_level_cluster(cluster_list, ...);
       break;
   ```

3. **Add action handler** in `zb_action_handler()`:
   ```c
   case ESP_ZB_CORE_LEVEL_CONTROL_CB_ID:
       // Handle level change commands
       break;
   ```

4. **Add device ID mapping** in `esp_zb_task()`:
   ```c
   case COMPONENT_DIMMER:
       device_id = ESP_ZB_HA_DIMMABLE_LIGHT_DEVICE_ID;
       break;
   ```

### User Application Pattern

1. Initialize library once at startup
2. Register all components before starting
3. Start Zigbee stack (this blocks forever)
4. Use FreeRTOS tasks for sensor updates
5. Use callbacks for output state changes

### Cluster Creation Pattern (Internal)
For each component, the library creates:
1. Basic cluster (manufacturer/model info)
2. Identify cluster (required by HA profile)
3. Type-specific cluster (On/Off, Temperature, etc.)

### Attribute Reporting Pattern (Internal)
When `zb_component_sensor_update()` is called:
1. Update local attribute via `esp_zb_zcl_set_attribute_val()`
2. Build report command with endpoint, cluster, attribute ID
3. Send to coordinator (address 0x0000, endpoint 1) via `esp_zb_zcl_report_attr_cmd_req()`

## Important Notes

### Component Library
- **Maximum components**: 32 per device (configurable via `MAX_COMPONENTS` in `zb_component_lib.c`)
- **Device role**: All devices are End Devices (ZED), not routers or coordinators
- **Endpoint allocation**: Starts at 10, increments for each component (10, 11, 12...)
- **GPIO auto-configuration**: Automatic based on component direction and type
- **Sensor value formats**:
  - Temperature: 0.01°C units (2150 = 21.50°C)
  - Humidity: 0.01% units (4500 = 45.00%)
  - Integer: Raw int32_t value
  - Binary: 0 or 1
- **State callbacks**: Only triggered for output components when Zigbee commands change state
- **Thread safety**: Library is not thread-safe; call functions from same task or use mutex
- **Naming**: Component names appear in Home Assistant and should be descriptive