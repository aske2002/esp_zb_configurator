# Quick Start Guide

## Configure Your Device in 3 Simple Steps

### Step 1: Edit `main/device_config.h`

This is where you define what your device does. Just add or remove components from the array:

```c
static const component_config_t device_components[] = {
    /* Switch on GPIO 2 - Control via Home Assistant */
    {COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Relay Switch"},

    /* Temperature sensor - Reads ESP32 internal temperature */
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "ESP32 Temperature"},
};
```

### Step 2: Build and Flash

```bash
idf.py build
idf.py -p PORT flash monitor
```

### Step 3: Pair with Home Assistant

1. Put your Zigbee coordinator (Zigbee2MQTT, ZHA, etc.) in pairing mode
2. The device will automatically join the network
3. Components will appear in Home Assistant with the names you configured

## Component Types

### Switch (Controllable Output)
```c
{COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Living Room Light"}
```
- Controls a GPIO pin (high/low)
- Can be turned ON/OFF from Home Assistant
- Perfect for: Relays, LEDs, actuators

### Temperature Sensor
```c
{COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "Room Temperature"}
```
- Uses ESP32's built-in temperature sensor
- Reports temperature in °C to Home Assistant
- Updates every 30 seconds (configurable in `device_config.h`)

### Humidity Sensor
```c
{COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_HUMIDITY, "Room Humidity"}
```
- For external humidity sensors (DHT22, SHT3x, etc.)
- Update values using `zb_component_sensor_update()` in your code
- Reports humidity in % to Home Assistant

### Binary Sensor
```c
{COMPONENT_DIR_IN, GPIO_NUM_9, COMPONENT_SENSOR_BINARY, "Front Door"}
```
- Reads GPIO state (open/closed, motion detected, etc.)
- Perfect for: Door sensors, motion detectors, buttons
- Reports 0 or 1 to Home Assistant

### Integer Sensor
```c
{COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_INT, "Power Consumption"}
```
- For any numeric value
- Update using `zb_component_sensor_update()` in your code
- Perfect for: Power meters, counters, custom sensors

## Example Configurations

### Simple Light Switch
```c
static const component_config_t device_components[] = {
    {COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Light"},
};
```

### Temperature + Humidity Sensor
```c
static const component_config_t device_components[] = {
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "Temperature"},
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_HUMIDITY, "Humidity"},
};
```

### Smart Socket with Power Monitoring
```c
static const component_config_t device_components[] = {
    {COMPONENT_DIR_OUT, GPIO_NUM_2, COMPONENT_SWITCH, "Socket"},
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_INT, "Power (W)"},
};
```

### Door Sensor
```c
static const component_config_t device_components[] = {
    {COMPONENT_DIR_IN, GPIO_NUM_9, COMPONENT_SENSOR_BINARY, "Front Door"},
};
```

### Multi-Room Sensor Hub
```c
static const component_config_t device_components[] = {
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "Living Room Temp"},
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_TEMP, "Bedroom Temp"},
    {COMPONENT_DIR_IN, GPIO_NUM_NC, COMPONENT_SENSOR_HUMIDITY, "Living Room Humidity"},
    {COMPONENT_DIR_IN, GPIO_NUM_9, COMPONENT_SENSOR_BINARY, "Motion Detector"},
};
```

## Customizing Settings

In `device_config.h`, you can change:

### Update Interval
```c
#define TEMP_SENSOR_UPDATE_INTERVAL_MS  (30000)  /* 30 seconds */
```

### Manufacturer Name
```c
#define ZB_MANUFACTURER_NAME  "YourName"
```

### Temperature Range
```c
#define TEMP_SENSOR_MIN_VALUE  (-10)  /* °C */
#define TEMP_SENSOR_MAX_VALUE  (80)   /* °C */
```

## Adding Custom Logic

### Switch State Changed Callback

Edit the `switch_state_changed()` function in `example_app.c`:

```c
static void switch_state_changed(zb_component_handle_t handle, bool state, void *user_data)
{
    const char *name = (const char *)user_data;
    ESP_LOGI(TAG, "Switch '%s' changed to: %s", name, state ? "ON" : "OFF");

    // Add your custom code here
    if (state) {
        // Switch turned ON
        // Control relay, LED, etc.
    } else {
        // Switch turned OFF
    }
}
```

### Reading External Sensors

For external sensors (DHT22, BME280, etc.), update the `sensor_update_task()` function:

```c
while (1) {
    // Read your external sensor
    float temperature = read_your_sensor();  // Implement this

    // Convert to Zigbee format (0.01°C units)
    int32_t temp_zigbee = (int32_t)(temperature * 100);

    // Update Zigbee
    zb_component_sensor_update(temp_component, temp_zigbee);

    vTaskDelay(pdMS_TO_TICKS(TEMP_SENSOR_UPDATE_INTERVAL_MS));
}
```

## GPIO Pin Reference (ESP32-C6)

Safe GPIO pins for use:
- **GPIO 0-7**: General purpose
- **GPIO 8-9**: General purpose (with pull-ups)
- **GPIO 18-21**: SPI (if not using SPI flash)

Avoid:
- **GPIO 12-13**: JTAG (used for debugging)
- **GPIO 15**: USB
- **GPIO_NUM_NC**: Use this for non-GPIO sensors

## Troubleshooting

### Device not joining network
- Check that your Zigbee coordinator is in pairing mode
- Try erasing flash: `idf.py -p PORT erase-flash`
- Check logs: `idf.py -p PORT monitor`

### Switch doesn't control GPIO
- Verify GPIO pin number is correct
- Check GPIO isn't used by another peripheral
- Use a multimeter to verify voltage changes

### Temperature not updating
- ESP32 internal sensor can be inaccurate (±5°C)
- Sensor needs warm-up time (30-60 seconds)
- Check logs for error messages

### Component names not appearing in Home Assistant
- Names are sent during pairing
- If you change names, re-pair the device
- Check Zigbee coordinator logs

## Next Steps

1. **Test your configuration**: Build, flash, and verify all components work
2. **Add more components**: Edit `device_config.h` and add new sensors/switches
3. **Customize behavior**: Modify callbacks in `example_app.c`
4. **Add external sensors**: Integrate I2C, SPI, or 1-Wire sensors
5. **Create automations**: Use Home Assistant to create rules

## Support

- Component Library Docs: `extra_components/zb_component_lib/README.md`
- Full README: `README.md`
- ESP-IDF Docs: https://docs.espressif.com/projects/esp-idf
