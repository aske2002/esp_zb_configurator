# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an ESP-IDF Zigbee project for ESP32 devices that implements a Zigbee Window Covering (curtain) device. The project name is **GardinESP32_V2** and supports ESP32-C6 and other ESP32 variants with Zigbee capabilities.

The project implements a motorized curtain controller using a stepper motor (controlled via ULN2003 driver pins IN1-IN4) with limit switches for open/close positions, all controlled via Zigbee Home Automation protocol.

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

### Dual Implementation Structure

The project contains TWO separate complete implementations in `main/`:

1. **esp_zigbee_gateway.c** - Window Covering (curtain) device implementation (this is the active implementation based on CMakeLists.txt)
2. **esp_zigbee_switch.c** - Identical copy/alternative implementation

Both files are compiled but only the gateway implementation appears to be the primary one. They share the header `esp_zigbee_gateway.h`.

### Core Components

**Main Application** (`main/`):
- `esp_zigbee_gateway.c`: Main Zigbee end device implementation
  - Motor control logic for stepper motor (4-step sequence)
  - Zigbee Window Covering cluster implementation
  - Limit switch handling (GPIO 7 = open, GPIO 8 = close)
  - Zigbee action handlers for UP/DOWN/STOP commands
  - Entry point: `app_main()` at line 448
- `esp_zigbee_gateway.h`: Configuration defines and macros
  - Zigbee endpoint: 10
  - Device role: ESP_ZB_DEVICE_TYPE_ED (End Device)
  - Manufacturer: "AskeKoed"

**Custom Component Drivers** (`extra_components/`):
- `temp_sensor_driver/`: Temperature sensor abstraction (legacy/unused in current implementation)
- `switch_driver/`: GPIO switch/button handling utilities (legacy/unused in current implementation)

**Managed Dependencies** (`managed_components/`):
- `espressif__esp-zboss-lib`: Zigbee ZBOSS stack (~1.6.0)
- `espressif__esp-zigbee-lib`: ESP Zigbee library (~1.6.0)
- `protocol_examples_common`: ESP-IDF WiFi/network examples (from IDF_PATH)

**Dependencies** (`main/idf_component.yml`):
- Requires ESP-IDF >= 5.0.0
- Uses IDF component manager for Zigbee libraries

### Zigbee Device Architecture

The device is configured as a Zigbee End Device (ZED) implementing:
- **Profile**: Home Automation (HA)
- **Device Type**: Window Covering (Curtain)
- **Endpoint**: 10
- **Key Clusters**:
  - Basic (manufacturer/model info)
  - Identify
  - Groups
  - Scenes
  - Window Covering (lift percentage, operational status)

### Motor Control Flow

1. Zigbee commands (UP/DOWN/STOP) arrive via `zb_action_handler()`
2. Commands are processed in `ESP_ZB_CORE_WINDOW_COVERING_MOVEMENT_CB_ID` case
3. Motor state is set (MOTOR_OPENING/MOTOR_CLOSING/MOTOR_IDLE)
4. Dedicated `motor_task()` (FreeRTOS task) continuously runs stepper sequence
5. Limit switches trigger position updates and stop motor
6. Attribute reporting sends lift percentage back to Zigbee coordinator

### Key Callback Handlers

- `zb_action_handler()`: Main Zigbee action dispatcher
- `zb_attribute_reporting_handler()`: Handles incoming attribute reports
- `zb_read_attr_resp_handler()`: Processes read attribute responses
- `zb_configure_report_resp_handler()`: Handles reporting configuration responses
- Window covering movement handling via `ESP_ZB_CORE_WINDOW_COVERING_MOVEMENT_CB_ID`

## Hardware Configuration

### GPIO Pins
- **IN1-IN4** (GPIO 2,3,4,6): ULN2003 stepper driver inputs
- **LIMIT_OPEN** (GPIO 7): Open position limit switch (pull-up enabled)
- **LIMIT_CLOSE** (GPIO 8): Close position limit switch (pull-up enabled)

### Partition Table
Custom partition layout in `partitions.csv`:
- NVS: 0x9000, 24KB (Zigbee persistent storage)
- PHY Init: 0xf000, 4KB
- Factory App: 0x10000, 1400KB
- zb_storage: 0x16e000, 16KB (Zigbee data)
- zb_fct: 0x172000, 1KB (Zigbee factory)
- rcp_fw: 0x173000, 500KB (RCP firmware for dual-chip setup)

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

## Code Structure Patterns

### Cluster Creation Pattern
Window covering clusters are created in `curtain_clusters_create()` which sets up:
1. Basic cluster with manufacturer/model attributes
2. Identify, Groups, Scenes clusters
3. Window Covering cluster with lift percentage attribute

### Endpoint Registration Pattern
1. Create cluster list via `curtain_clusters_create()`
2. Create endpoint list via `curtain_ep_create()`
3. Register device with `esp_zb_device_register()`
4. Register action handlers with `esp_zb_core_action_handler_register()`
5. Start Zigbee stack with `esp_zb_start(false)`
6. Enter main loop with `esp_zb_stack_main_loop()`

### Attribute Reporting Pattern
Updates to Zigbee coordinator use `esp_zb_zcl_report_attr_cmd_req()`:
1. Set local attribute value via `esp_zb_zcl_set_attribute_val()`
2. Build report command structure with endpoint, cluster, attribute ID
3. Send report to coordinator (address 0x0000, endpoint 1)

## Important Notes

- This is an END DEVICE, not a coordinator/gateway despite the filename `esp_zigbee_gateway.c`
- The README.md describes a gateway setup with RCP, but the actual code implements a curtain end device
- Two limit switches are required for proper operation (must reach either limit to know position)
- Initial lift percentage is set to 0xFF (unknown) until a limit switch is triggered
- Motor uses 4-step full-step sequence with 20ms delay between steps
- WiFi/network examples are included but not actively used in curtain implementation
