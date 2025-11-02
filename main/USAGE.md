# Simple Zigbee Device API Usage

Configure your entire Zigbee device in `main.c` using a simple, event-driven API.

## Basic Structure

```c
void app_main(void)
{
    // 1. Register components
    zb_device_t switch = register_component(2, ZB_SWITCH, "Light");
    zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");

    // 2. Add event listeners
    on_event(temp, is_above(5000), turn_off(switch));

    // 3. Start Zigbee
    start_zigbee();
}
```

## Component Types

### ZB_SWITCH
Controllable switch/relay/light
```c
zb_device_t light = register_component(2, ZB_SWITCH, "Living Room Light");
```
- GPIO goes HIGH when ON, LOW when OFF
- Controllable from Home Assistant
- Use in actions: `turn_on()`, `turn_off()`, `toggle()`

### ZB_TEMP_SENSOR
Temperature sensor
```c
zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Room Temp");
```
- Use `-1` for GPIO (uses internal sensor)
- Update with `update_sensor(temp, value_in_0_01_celsius)`
- Example: `update_sensor(temp, 2150)` = 21.50°C

### ZB_HUMIDITY_SENSOR
Humidity sensor
```c
zb_device_t humidity = register_component(-1, ZB_HUMIDITY_SENSOR, "Humidity");
```
- Update with `update_sensor(humidity, value_in_0_01_percent)`
- Example: `update_sensor(humidity, 4500)` = 45.00%

### ZB_BINARY_SENSOR
Binary sensor (door, motion, button, etc.)
```c
zb_device_t door = register_component(9, ZB_BINARY_SENSOR, "Front Door");
```
- Update with `update_sensor(door, 0)` or `update_sensor(door, 1)`
- 0 = closed/off, 1 = open/on

### ZB_INT_SENSOR
Generic integer sensor
```c
zb_device_t power = register_component(-1, ZB_INT_SENSOR, "Power Usage");
```
- Update with any integer value
- Example: `update_sensor(power, 1250)` = 1250 watts

## Event Conditions

### is_above(threshold)
Trigger when value > threshold
```c
on_event(temp, is_above(5000), turn_off(heater));  // > 50°C
```

### is_below(threshold)
Trigger when value < threshold
```c
on_event(temp, is_below(1500), turn_on(heater));  // < 15°C
```

### is_between(min, max)
Trigger when value is between min and max
```c
on_event(temp, is_between(2000, 2500), log_msg("Comfortable temp"));
```

### is_equal(value)
Trigger when value equals target
```c
on_event(door, is_equal(1), log_msg("Door opened!"));
```

### always()
Trigger on any change
```c
on_event(button, always(), toggle(light));
```

## Event Actions

### turn_on(device)
Turn device on
```c
on_event(temp, is_below(1500), turn_on(heater));
```

### turn_off(device)
Turn device off
```c
on_event(temp, is_above(5000), turn_off(heater));
```

### toggle(device)
Toggle device state
```c
on_event(button, always(), toggle(light));
```

### log_msg(message)
Log a message
```c
on_event(temp, is_above(7000), log_msg("WARNING: Temperature critical!"));
```

## Manual Control

### set_state(device, state)
Manually control a switch
```c
set_state(my_switch, true);   // Turn on
set_state(my_switch, false);  // Turn off
```

### get_state(device)
Get current switch state
```c
bool is_on = get_state(my_switch);
```

### update_sensor(device, value)
Update a sensor value
```c
update_sensor(temp_sensor, 2350);  // 23.50°C
```

## Complete Examples

### Temperature-Controlled Fan
```c
void app_main(void)
{
    zb_device_t fan = register_component(2, ZB_SWITCH, "Fan");
    zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");

    // Turn on fan when hot
    on_event(temp, is_above(2800), turn_on(fan));

    // Turn off fan when cool
    on_event(temp, is_below(2400), turn_off(fan));

    // Create task to read temperature...
    start_zigbee();
}
```

### Smart Thermostat
```c
void app_main(void)
{
    zb_device_t heater = register_component(2, ZB_SWITCH, "Heater");
    zb_device_t cooler = register_component(3, ZB_SWITCH, "AC");
    zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");

    // Too cold: turn on heater
    on_event(temp, is_below(1800), turn_on(heater));

    // Warm enough: turn off heater
    on_event(temp, is_above(2200), turn_off(heater));

    // Too hot: turn on AC
    on_event(temp, is_above(2800), turn_on(cooler));

    // Cool enough: turn off AC
    on_event(temp, is_below(2400), turn_off(cooler));

    start_zigbee();
}
```

### Door Sensor with Light
```c
void app_main(void)
{
    zb_device_t light = register_component(2, ZB_SWITCH, "Entry Light");
    zb_device_t door = register_component(9, ZB_BINARY_SENSOR, "Front Door");

    // Turn on light when door opens
    on_event(door, is_equal(1), turn_on(light));

    // Turn off light when door closes (after delay)
    on_event(door, is_equal(0), turn_off(light));

    start_zigbee();
}
```

### Multi-Sensor Hub
```c
void app_main(void)
{
    // Sensors
    zb_device_t temp = register_component(-1, ZB_TEMP_SENSOR, "Temperature");
    zb_device_t humidity = register_component(-1, ZB_HUMIDITY_SENSOR, "Humidity");
    zb_device_t door = register_component(9, ZB_BINARY_SENSOR, "Door");
    zb_device_t motion = register_component(10, ZB_BINARY_SENSOR, "Motion");

    // Actuators
    zb_device_t fan = register_component(2, ZB_SWITCH, "Fan");
    zb_device_t light = register_component(3, ZB_SWITCH, "Light");

    // Fan control
    on_event(temp, is_above(2800), turn_on(fan));
    on_event(temp, is_below(2400), turn_off(fan));

    // Light control
    on_event(motion, is_equal(1), turn_on(light));

    // Alerts
    on_event(door, is_equal(1), log_msg("Door opened!"));
    on_event(temp, is_above(5000), log_msg("High temperature alert!"));

    start_zigbee();
}
```

## Reading Sensors

### ESP32 Internal Temperature
```c
temperature_sensor_handle_t sensor;
temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
temperature_sensor_install(&config, &sensor);
temperature_sensor_enable(sensor);

// In task loop:
float temp_celsius;
temperature_sensor_get_celsius(sensor, &temp_celsius);
update_sensor(temp_sensor, (int32_t)(temp_celsius * 100));
```

### External I2C Sensor (e.g., BME280)
```c
// In task loop:
float temp = bme280_read_temperature();  // Your sensor function
float humidity = bme280_read_humidity();

update_sensor(temp_sensor, (int32_t)(temp * 100));
update_sensor(humidity_sensor, (int32_t)(humidity * 100));
```

### GPIO Button
```c
// In task loop:
int button_state = gpio_get_level(GPIO_NUM_9);
update_sensor(button_sensor, button_state);
```

## Temperature Value Format

Temperature is in **0.01°C units**:
- 20.00°C = `2000`
- 25.50°C = `2550`
- -5.25°C = `-525`
- 100.00°C = `10000`

Example conversions:
```c
float celsius = 21.5;
int32_t zigbee_value = (int32_t)(celsius * 100);  // 2150

// Or reverse:
int32_t zigbee_value = 2150;
float celsius = (float)zigbee_value / 100.0;  // 21.5
```

## Tips

1. **Use meaningful names**: They appear in Home Assistant
2. **Temperature thresholds**: Remember to multiply by 100 (25°C = 2500)
3. **Multiple events**: You can add multiple events per sensor
4. **GPIO pins**: Use `-1` for sensors that don't need GPIO
5. **Event order**: Events are checked in the order you register them
6. **Sensor updates**: Call `update_sensor()` regularly in a FreeRTOS task

## Debugging

Enable logging:
```c
esp_log_level_set("*", ESP_LOG_INFO);
esp_log_level_set("ZB_DEVICE", ESP_LOG_DEBUG);
```

You'll see:
- Component registration
- Event registration
- Event triggers
- State changes
