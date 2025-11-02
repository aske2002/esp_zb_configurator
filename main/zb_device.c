/*
 * Simple Zigbee Device API Implementation
 */

#include "zb_device.h"
#include "zb_component_lib.h"
#include "esp_log.h"
#include "esp_check.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "ZB_DEVICE";

#define MAX_DEVICES 32
#define MAX_EVENTS 64

/* Device structure */
typedef struct zb_device_s {
    zb_component_handle_t handle;
    zb_device_type_t type;
    gpio_num_t gpio;
    char name[32];
    bool state;
    int32_t value;
} zb_device_struct_t;

/* Condition with context */
typedef struct {
    int32_t value1;
    int32_t value2;
} condition_ctx_t;

/* Action with context */
typedef struct {
    zb_device_t device;
    const char *message;
} action_ctx_t;

/* Event structure */
typedef struct {
    zb_device_t device;
    zb_condition_fn condition;
    zb_action_fn action;
    condition_ctx_t condition_ctx;
    action_ctx_t action_ctx;
    bool active;
} zb_event_t;

/* Global state */
static struct {
    zb_device_struct_t devices[MAX_DEVICES];
    int num_devices;
    zb_event_t events[MAX_EVENTS];
    int num_events;
    /* Temporary storage for building next event */
    condition_ctx_t temp_condition_ctx;
    action_ctx_t temp_action_ctx;
} g_state = {0};

/* ==================== CONDITION IMPLEMENTATIONS ==================== */

static bool condition_above(int32_t value, condition_ctx_t *ctx) {
    return value > ctx->value1;
}

static bool condition_below(int32_t value, condition_ctx_t *ctx) {
    return value < ctx->value1;
}

static bool condition_between(int32_t value, condition_ctx_t *ctx) {
    return value >= ctx->value1 && value <= ctx->value2;
}

static bool condition_equal(int32_t value, condition_ctx_t *ctx) {
    return value == ctx->value1;
}

static bool condition_always(int32_t value, condition_ctx_t *ctx) {
    (void)ctx;
    return true;
}

/* ==================== ACTION IMPLEMENTATIONS ==================== */

static void action_turn_on(action_ctx_t *ctx) {
    if (ctx->device) {
        set_state(ctx->device, true);
    }
}

static void action_turn_off(action_ctx_t *ctx) {
    if (ctx->device) {
        set_state(ctx->device, false);
    }
}

static void action_toggle(action_ctx_t *ctx) {
    if (ctx->device) {
        set_state(ctx->device, !ctx->device->state);
    }
}

static void action_log(action_ctx_t *ctx) {
    if (ctx->message) {
        ESP_LOGI(TAG, "%s", ctx->message);
    }
}

/* ==================== CONDITION HELPERS ==================== */

zb_condition_fn is_above(int32_t threshold) {
    g_state.temp_condition_ctx.value1 = threshold;
    g_state.temp_condition_ctx.value2 = 0;
    return (zb_condition_fn)condition_above;
}

zb_condition_fn is_below(int32_t threshold) {
    g_state.temp_condition_ctx.value1 = threshold;
    g_state.temp_condition_ctx.value2 = 0;
    return (zb_condition_fn)condition_below;
}

zb_condition_fn is_between(int32_t min, int32_t max) {
    g_state.temp_condition_ctx.value1 = min;
    g_state.temp_condition_ctx.value2 = max;
    return (zb_condition_fn)condition_between;
}

zb_condition_fn is_equal(int32_t target) {
    g_state.temp_condition_ctx.value1 = target;
    g_state.temp_condition_ctx.value2 = 0;
    return (zb_condition_fn)condition_equal;
}

zb_condition_fn always(void) {
    g_state.temp_condition_ctx.value1 = 0;
    g_state.temp_condition_ctx.value2 = 0;
    return (zb_condition_fn)condition_always;
}

/* ==================== ACTION HELPERS ==================== */

zb_action_fn turn_on(zb_device_t device) {
    g_state.temp_action_ctx.device = device;
    g_state.temp_action_ctx.message = NULL;
    return (zb_action_fn)action_turn_on;
}

zb_action_fn turn_off(zb_device_t device) {
    g_state.temp_action_ctx.device = device;
    g_state.temp_action_ctx.message = NULL;
    return (zb_action_fn)action_turn_off;
}

zb_action_fn toggle(zb_device_t device) {
    g_state.temp_action_ctx.device = device;
    g_state.temp_action_ctx.message = NULL;
    return (zb_action_fn)action_toggle;
}

zb_action_fn log_msg(const char *message) {
    g_state.temp_action_ctx.device = NULL;
    g_state.temp_action_ctx.message = message;
    return (zb_action_fn)action_log;
}

/* ==================== COMPONENT CALLBACK ==================== */

static void component_state_changed(zb_component_handle_t handle, bool state, void *user_data) {
    zb_device_t device = (zb_device_t)user_data;
    device->state = state;
    ESP_LOGI(TAG, "Device '%s' state changed to %s", device->name, state ? "ON" : "OFF");
}

/* ==================== REGISTER COMPONENT ==================== */

zb_device_t register_component(int gpio, zb_device_type_t type, const char *name) {
    if (g_state.num_devices >= MAX_DEVICES) {
        ESP_LOGE(TAG, "Maximum devices reached");
        return NULL;
    }

    zb_device_t device = &g_state.devices[g_state.num_devices++];

    device->type = type;
    device->gpio = (gpio < 0) ? GPIO_NUM_NC : (gpio_num_t)gpio;
    device->state = false;
    device->value = 0;
    device->handle = NULL;  /* Will be set when Zigbee starts */
    strncpy(device->name, name, sizeof(device->name) - 1);

    ESP_LOGI(TAG, "Registered device '%s' (GPIO %d, type %d)", name, gpio, type);
    return device;
}

/* ==================== EVENT SYSTEM ==================== */

void on_event(zb_device_t device, zb_condition_fn condition, zb_action_fn action) {
    if (g_state.num_events >= MAX_EVENTS) {
        ESP_LOGE(TAG, "Maximum events reached");
        return;
    }

    zb_event_t *event = &g_state.events[g_state.num_events++];
    event->device = device;
    event->condition = condition;
    event->action = action;
    event->condition_ctx = g_state.temp_condition_ctx;
    event->action_ctx = g_state.temp_action_ctx;
    event->active = true;

    /* Clear temp storage */
    memset(&g_state.temp_condition_ctx, 0, sizeof(condition_ctx_t));
    memset(&g_state.temp_action_ctx, 0, sizeof(action_ctx_t));

    ESP_LOGI(TAG, "Event registered for device '%s'", device->name);
}

/* Check and trigger events */
static void check_events(zb_device_t device, int32_t value) {
    for (int i = 0; i < g_state.num_events; i++) {
        zb_event_t *event = &g_state.events[i];

        if (!event->active || event->device != device) {
            continue;
        }

        /* Type cast to proper function signature and check condition */
        typedef bool (*condition_fn_with_ctx)(int32_t, condition_ctx_t*);
        condition_fn_with_ctx cond = (condition_fn_with_ctx)event->condition;

        if (cond && cond(value, &event->condition_ctx)) {
            ESP_LOGI(TAG, "Event triggered for device '%s' (value: %ld)",
                     device->name, value);

            /* Execute action */
            typedef void (*action_fn_with_ctx)(action_ctx_t*);
            action_fn_with_ctx act = (action_fn_with_ctx)event->action;

            if (act) {
                act(&event->action_ctx);
            }
        }
    }
}

/* ==================== DEVICE CONTROL ==================== */

void set_state(zb_device_t device, bool state) {
    if (!device || !device->handle) {
        return;
    }

    device->state = state;

    /* Set GPIO if applicable */
    if (device->gpio != GPIO_NUM_NC) {
        gpio_set_level(device->gpio, state ? 1 : 0);
    }

    ESP_LOGI(TAG, "Set device '%s' to %s", device->name, state ? "ON" : "OFF");
}

bool get_state(zb_device_t device) {
    return device ? device->state : false;
}

void update_sensor(zb_device_t device, int32_t value) {
    if (!device || !device->handle) {
        return;
    }

    device->value = value;

    /* Update component library */
    zb_component_sensor_update(device->handle, value);

    /* Check events */
    check_events(device, value);
}

/* ==================== START ZIGBEE ==================== */

void start_zigbee(void) {
    ESP_LOGI(TAG, "==============================================");
    ESP_LOGI(TAG, "  Starting Zigbee Device");
    ESP_LOGI(TAG, "  Devices: %d", g_state.num_devices);
    ESP_LOGI(TAG, "  Events: %d", g_state.num_events);
    ESP_LOGI(TAG, "==============================================");

    /* Initialize component library */
    ESP_ERROR_CHECK(zb_component_lib_init());

    /* Now register all devices with the Zigbee library */
    for (int i = 0; i < g_state.num_devices; i++) {
        zb_device_t device = &g_state.devices[i];

        /* Map type to component library types */
        zb_component_type_t comp_type;
        zb_component_dir_t comp_dir;

        switch (device->type) {
            case ZB_SWITCH:
                comp_type = COMPONENT_SWITCH;
                comp_dir = COMPONENT_DIR_OUT;
                break;
            case ZB_TEMP_SENSOR:
                comp_type = COMPONENT_SENSOR_TEMP;
                comp_dir = COMPONENT_DIR_IN;
                break;
            case ZB_HUMIDITY_SENSOR:
                comp_type = COMPONENT_SENSOR_HUMIDITY;
                comp_dir = COMPONENT_DIR_IN;
                break;
            case ZB_INT_SENSOR:
                comp_type = COMPONENT_SENSOR_INT;
                comp_dir = COMPONENT_DIR_IN;
                break;
            case ZB_BINARY_SENSOR:
                comp_type = COMPONENT_SENSOR_BINARY;
                comp_dir = COMPONENT_DIR_IN;
                break;
            default:
                ESP_LOGE(TAG, "Unknown device type %d", device->type);
                continue;
        }

        /* Register with component library */
        device->handle = zb_component_register(comp_dir, device->gpio, comp_type, device->name);

        if (!device->handle) {
            ESP_LOGE(TAG, "Failed to register component '%s'", device->name);
            continue;
        }

        /* Set callback for output components */
        if (comp_dir == COMPONENT_DIR_OUT) {
            zb_component_set_state_callback(device->handle, component_state_changed, device);
        }

        ESP_LOGI(TAG, "✓ Zigbee registered: '%s'", device->name);
    }

    /* Start Zigbee stack */
    ESP_LOGI(TAG, "Make sure your Zigbee coordinator is in pairing mode!");
    zb_component_start();
}
