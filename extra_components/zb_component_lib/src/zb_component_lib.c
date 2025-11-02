/*
 * Zigbee Component Library Implementation
 * SPDX-License-Identifier: CC0-1.0
 */

#include "zb_component_lib.h"
#include "esp_log.h"
#include "esp_check.h"
#include "nvs_flash.h"
#include "ha/esp_zigbee_ha_standard.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "ZB_COMPONENT_LIB";

#define MAX_COMPONENTS 32
#define BASE_ENDPOINT 10
#define MAX_NAME_LEN 32

/* Component structure */
typedef struct zb_component_s {
    uint8_t endpoint;
    gpio_num_t gpio;
    zb_component_type_t type;
    zb_component_dir_t dir;
    char name[MAX_NAME_LEN];
    bool state;  /* For switches/binary sensors */
    int32_t value;  /* For numeric sensors */
    zb_component_state_changed_cb_t callback;
    void *user_data;
    bool registered;
} zb_component_t;

/* Global state */
static struct {
    zb_component_t components[MAX_COMPONENTS];
    uint8_t num_components;
    uint32_t channel_mask;
    char manufacturer[32];
    bool install_code_policy;
    bool initialized;
} g_zb_lib = {
    .num_components = 0,
    .channel_mask = ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK,
    .manufacturer = "AskeKoed",
    .install_code_policy = false,
    .initialized = false,
};

/* Forward declarations */
static esp_err_t configure_gpio(zb_component_t *component);
static esp_zb_cluster_list_t *create_clusters_for_component(zb_component_t *component);
static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message);
static void esp_zb_task(void *pvParameters);

/* Configuration */
void zb_component_config(uint32_t channel_mask, const char *manufacturer, bool install_code_policy)
{
    g_zb_lib.channel_mask = channel_mask;
    if (manufacturer) {
        strncpy(g_zb_lib.manufacturer, manufacturer, sizeof(g_zb_lib.manufacturer) - 1);
    }
    g_zb_lib.install_code_policy = install_code_policy;
}

/* Initialize library */
esp_err_t zb_component_lib_init(void)
{
    if (g_zb_lib.initialized) {
        ESP_LOGW(TAG, "Library already initialized");
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Initializing Zigbee Component Library");

    /* Initialize NVS */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    g_zb_lib.initialized = true;
    return ESP_OK;
}

/* Configure GPIO for component */
static esp_err_t configure_gpio(zb_component_t *component)
{
    if (component->gpio == GPIO_NUM_NC) {
        return ESP_OK;  /* No GPIO to configure */
    }

    gpio_reset_pin(component->gpio);

    if (component->dir == COMPONENT_DIR_OUT) {
        /* Output: switches, lights, etc. */
        ESP_RETURN_ON_ERROR(
            gpio_set_direction(component->gpio, GPIO_MODE_OUTPUT),
            TAG, "Failed to set GPIO %d as output", component->gpio
        );
        gpio_set_level(component->gpio, 0);
        ESP_LOGI(TAG, "Configured GPIO %d as output", component->gpio);
    } else {
        /* Input: sensors, buttons, etc. */
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << component->gpio),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
        };
        ESP_RETURN_ON_ERROR(
            gpio_config(&io_conf),
            TAG, "Failed to configure GPIO %d as input", component->gpio
        );
        ESP_LOGI(TAG, "Configured GPIO %d as input with pull-up", component->gpio);
    }

    return ESP_OK;
}

/* Register a component */
zb_component_handle_t zb_component_register(
    zb_component_dir_t dir,
    gpio_num_t gpio_num,
    zb_component_type_t type,
    const char *name)
{
    if (!g_zb_lib.initialized) {
        ESP_LOGE(TAG, "Library not initialized. Call zb_component_lib_init() first");
        return NULL;
    }

    if (g_zb_lib.num_components >= MAX_COMPONENTS) {
        ESP_LOGE(TAG, "Maximum number of components (%d) reached", MAX_COMPONENTS);
        return NULL;
    }

    zb_component_t *comp = &g_zb_lib.components[g_zb_lib.num_components];

    comp->endpoint = BASE_ENDPOINT + g_zb_lib.num_components;
    comp->gpio = gpio_num;
    comp->type = type;
    comp->dir = dir;
    comp->state = false;
    comp->value = 0;
    comp->callback = NULL;
    comp->user_data = NULL;
    comp->registered = false;

    strncpy(comp->name, name ? name : "Unknown", MAX_NAME_LEN - 1);
    comp->name[MAX_NAME_LEN - 1] = '\0';

    /* Configure GPIO */
    if (configure_gpio(comp) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPIO for component %s", comp->name);
        return NULL;
    }

    g_zb_lib.num_components++;

    ESP_LOGI(TAG, "Registered component '%s' (endpoint %d, GPIO %d, type %d, dir %d)",
             comp->name, comp->endpoint, comp->gpio, comp->type, comp->dir);

    return comp;
}

/* Create Zigbee clusters for a component */
static esp_zb_cluster_list_t *create_clusters_for_component(zb_component_t *component)
{
    esp_zb_cluster_list_t *cluster_list = esp_zb_zcl_cluster_list_create();

    /* Manufacturer name with length prefix */
    char manuf_str[34];
    uint8_t manuf_len = strlen(g_zb_lib.manufacturer);
    manuf_str[0] = manuf_len;
    memcpy(manuf_str + 1, g_zb_lib.manufacturer, manuf_len);

    /* Model identifier with length prefix */
    char model_str[34];
    uint8_t model_len = strlen(CONFIG_IDF_TARGET);
    model_str[0] = model_len;
    memcpy(model_str + 1, CONFIG_IDF_TARGET, model_len);

    /* Basic cluster (all devices) */
    esp_zb_basic_cluster_cfg_t basic_cfg = {
        .zcl_version = ESP_ZB_ZCL_BASIC_ZCL_VERSION_DEFAULT_VALUE,
        .power_source = ESP_ZB_ZCL_BASIC_POWER_SOURCE_DEFAULT_VALUE,
    };
    esp_zb_attribute_list_t *basic_cluster = esp_zb_basic_cluster_create(&basic_cfg);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, manuf_str);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, model_str);
    esp_zb_cluster_list_add_basic_cluster(cluster_list, basic_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    /* Identify cluster (all devices) */
    esp_zb_identify_cluster_cfg_t identify_cfg = {
        .identify_time = ESP_ZB_ZCL_IDENTIFY_IDENTIFY_TIME_DEFAULT_VALUE,
    };
    esp_zb_cluster_list_add_identify_cluster(cluster_list,
        esp_zb_identify_cluster_create(&identify_cfg), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    /* Type-specific clusters */
    switch (component->type) {
        case COMPONENT_SWITCH: {
            /* On/Off cluster for switches */
            esp_zb_on_off_cluster_cfg_t on_off_cfg = {
                .on_off = ESP_ZB_ZCL_ON_OFF_ON_OFF_DEFAULT_VALUE,
            };
            esp_zb_cluster_list_add_on_off_cluster(cluster_list,
                esp_zb_on_off_cluster_create(&on_off_cfg), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
            ESP_LOGI(TAG, "Created On/Off cluster for switch '%s'", component->name);
            break;
        }

        case COMPONENT_SENSOR_TEMP: {
            /* Temperature measurement cluster */
            esp_zb_temperature_meas_cluster_cfg_t temp_cfg = {
                .measured_value = ESP_ZB_ZCL_TEMP_MEASUREMENT_MEASURED_VALUE_DEFAULT,
                .min_value = ESP_ZB_ZCL_TEMP_MEASUREMENT_MIN_MEASURED_VALUE_DEFAULT,
                .max_value = ESP_ZB_ZCL_TEMP_MEASUREMENT_MAX_MEASURED_VALUE_DEFAULT,
            };
            esp_zb_cluster_list_add_temperature_meas_cluster(cluster_list,
                esp_zb_temperature_meas_cluster_create(&temp_cfg), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
            ESP_LOGI(TAG, "Created Temperature cluster for sensor '%s'", component->name);
            break;
        }

        case COMPONENT_SENSOR_HUMIDITY: {
            /* Humidity measurement cluster */
            esp_zb_humidity_meas_cluster_cfg_t humidity_cfg = {
                .measured_value = ESP_ZB_ZCL_REL_HUMIDITY_MEASUREMENT_MEASURED_VALUE_DEFAULT,
                .min_value = ESP_ZB_ZCL_REL_HUMIDITY_MEASUREMENT_MIN_MEASURED_VALUE_DEFAULT,
                .max_value = ESP_ZB_ZCL_REL_HUMIDITY_MEASUREMENT_MAX_MEASURED_VALUE_DEFAULT,
            };
            esp_zb_cluster_list_add_humidity_meas_cluster(cluster_list,
                esp_zb_humidity_meas_cluster_create(&humidity_cfg), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
            ESP_LOGI(TAG, "Created Humidity cluster for sensor '%s'", component->name);
            break;
        }

        case COMPONENT_SENSOR_INT:
        case COMPONENT_SENSOR_BINARY: {
            /* Analog input cluster for generic sensors */
            esp_zb_analog_input_cluster_cfg_t analog_cfg = {
                .present_value = 0.0f,
                .out_of_service = ESP_ZB_ZCL_ANALOG_INPUT_OUT_OF_SERVICE_DEFAULT_VALUE,
                .status_flags = ESP_ZB_ZCL_ANALOG_INPUT_STATUS_FLAG_DEFAULT_VALUE,
            };
            esp_zb_cluster_list_add_analog_input_cluster(cluster_list,
                esp_zb_analog_input_cluster_create(&analog_cfg), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
            ESP_LOGI(TAG, "Created Analog Input cluster for sensor '%s'", component->name);
            break;
        }

        default:
            ESP_LOGW(TAG, "Unknown component type %d", component->type);
            break;
    }

    return cluster_list;
}

/* Update sensor value */
esp_err_t zb_component_sensor_update(zb_component_handle_t handle, int32_t value)
{
    if (!handle || !handle->registered) {
        return ESP_ERR_INVALID_ARG;
    }

    zb_component_t *comp = handle;
    comp->value = value;

    /* Update Zigbee attribute based on component type */
    switch (comp->type) {
        case COMPONENT_SENSOR_TEMP: {
            int16_t temp_value = (int16_t)value;  /* Temperature in 0.01°C units */
            esp_zb_zcl_set_attribute_val(comp->endpoint,
                ESP_ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
                ESP_ZB_ZCL_CLUSTER_SERVER_ROLE,
                ESP_ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID,
                &temp_value, false);

            /* Report attribute */
            esp_zb_zcl_report_attr_cmd_t report_cmd = {
                .zcl_basic_cmd = {
                    .src_endpoint = comp->endpoint,
                    .dst_endpoint = 1,
                    .dst_addr_u.addr_short = 0x0000,
                },
                .clusterID = ESP_ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
                .attributeID = ESP_ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID,
            };
            esp_zb_zcl_report_attr_cmd_req(&report_cmd);
            ESP_LOGI(TAG, "Updated temperature sensor '%s' to %d (0.01°C)", comp->name, value);
            break;
        }

        case COMPONENT_SENSOR_HUMIDITY: {
            uint16_t humidity_value = (uint16_t)value;  /* Humidity in 0.01% units */
            esp_zb_zcl_set_attribute_val(comp->endpoint,
                ESP_ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT,
                ESP_ZB_ZCL_CLUSTER_SERVER_ROLE,
                ESP_ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID,
                &humidity_value, false);

            esp_zb_zcl_report_attr_cmd_t report_cmd = {
                .zcl_basic_cmd = {
                    .src_endpoint = comp->endpoint,
                    .dst_endpoint = 1,
                    .dst_addr_u.addr_short = 0x0000,
                },
                .clusterID = ESP_ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT,
                .attributeID = ESP_ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID,
            };
            esp_zb_zcl_report_attr_cmd_req(&report_cmd);
            ESP_LOGI(TAG, "Updated humidity sensor '%s' to %d (0.01%%)", comp->name, value);
            break;
        }

        case COMPONENT_SENSOR_INT:
        case COMPONENT_SENSOR_BINARY: {
            float analog_value = (float)value;
            esp_zb_zcl_set_attribute_val(comp->endpoint,
                ESP_ZB_ZCL_CLUSTER_ID_ANALOG_INPUT,
                ESP_ZB_ZCL_CLUSTER_SERVER_ROLE,
                ESP_ZB_ZCL_ATTR_ANALOG_INPUT_PRESENT_VALUE_ID,
                &analog_value, false);

            esp_zb_zcl_report_attr_cmd_t report_cmd = {
                .zcl_basic_cmd = {
                    .src_endpoint = comp->endpoint,
                    .dst_endpoint = 1,
                    .dst_addr_u.addr_short = 0x0000,
                },
                .clusterID = ESP_ZB_ZCL_CLUSTER_ID_ANALOG_INPUT,
                .attributeID = ESP_ZB_ZCL_ATTR_ANALOG_INPUT_PRESENT_VALUE_ID,
            };
            esp_zb_zcl_report_attr_cmd_req(&report_cmd);
            ESP_LOGI(TAG, "Updated sensor '%s' to %ld", comp->name, value);
            break;
        }

        default:
            return ESP_ERR_NOT_SUPPORTED;
    }

    return ESP_OK;
}

/* Get component state */
esp_err_t zb_component_get_state(zb_component_handle_t handle, bool *state)
{
    if (!handle || !state) {
        return ESP_ERR_INVALID_ARG;
    }

    *state = handle->state;
    return ESP_OK;
}

/* Set state change callback */
esp_err_t zb_component_set_state_callback(
    zb_component_handle_t handle,
    zb_component_state_changed_cb_t callback,
    void *user_data)
{
    if (!handle) {
        return ESP_ERR_INVALID_ARG;
    }

    handle->callback = callback;
    handle->user_data = user_data;
    return ESP_OK;
}

/* Handle On/Off commands */
static esp_err_t handle_on_off_command(const esp_zb_zcl_set_attr_value_message_t *message)
{
    ESP_RETURN_ON_FALSE(message, ESP_FAIL, TAG, "Empty message");

    /* Find component by endpoint */
    zb_component_t *comp = NULL;
    for (int i = 0; i < g_zb_lib.num_components; i++) {
        if (g_zb_lib.components[i].endpoint == message->info.dst_endpoint) {
            comp = &g_zb_lib.components[i];
            break;
        }
    }

    if (!comp) {
        ESP_LOGW(TAG, "Component not found for endpoint %d", message->info.dst_endpoint);
        return ESP_ERR_NOT_FOUND;
    }

    if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ON_OFF &&
        message->attribute.id == ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID) {

        bool new_state = *(bool *)message->attribute.data.value;
        comp->state = new_state;

        /* Update GPIO if applicable */
        if (comp->gpio != GPIO_NUM_NC) {
            gpio_set_level(comp->gpio, new_state ? 1 : 0);
        }

        ESP_LOGI(TAG, "Switch '%s' turned %s", comp->name, new_state ? "ON" : "OFF");

        /* Call user callback if registered */
        if (comp->callback) {
            comp->callback(comp, new_state, comp->user_data);
        }
    }

    return ESP_OK;
}

/* Zigbee action handler */
static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    esp_err_t ret = ESP_OK;

    switch (callback_id) {
        case ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID:
            ret = handle_on_off_command((esp_zb_zcl_set_attr_value_message_t *)message);
            break;
        default:
            ESP_LOGD(TAG, "Unhandled Zigbee action callback: 0x%x", callback_id);
            break;
    }

    return ret;
}

/* Zigbee signal handler - required by esp-zigbee-lib */
void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = *p_sg_p;

    switch (sig_type) {
        case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
            ESP_LOGI(TAG, "Zigbee stack initialized");
            esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
            break;

        case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
        case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
            if (err_status == ESP_OK) {
                ESP_LOGI(TAG, "Device started up in %s mode",
                    sig_type == ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START ? "factory-reset" : "normal");
                ESP_LOGI(TAG, "Start network steering");
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
            } else {
                ESP_LOGW(TAG, "Failed to initialize Zigbee stack (status: %s)", esp_err_to_name(err_status));
            }
            break;

        case ESP_ZB_BDB_SIGNAL_STEERING:
            if (err_status == ESP_OK) {
                esp_zb_ieee_addr_t extended_pan_id;
                esp_zb_get_extended_pan_id(extended_pan_id);
                ESP_LOGI(TAG, "Joined network successfully (Extended PAN ID: %02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x, PAN ID: 0x%04x, Channel:%d, Short Address: 0x%04x)",
                         extended_pan_id[7], extended_pan_id[6], extended_pan_id[5], extended_pan_id[4],
                         extended_pan_id[3], extended_pan_id[2], extended_pan_id[1], extended_pan_id[0],
                         esp_zb_get_pan_id(), esp_zb_get_current_channel(), esp_zb_get_short_address());
            } else {
                ESP_LOGI(TAG, "Network steering was not successful (status: %s)", esp_err_to_name(err_status));
                esp_zb_scheduler_alarm((esp_zb_callback_t)esp_zb_bdb_start_top_level_commissioning, ESP_ZB_BDB_MODE_NETWORK_STEERING, 1000);
            }
            break;

        default:
            ESP_LOGD(TAG, "Zigbee signal: %s (0x%x), status: %s",
                     esp_zb_zdo_signal_to_string(sig_type), sig_type,
                     esp_err_to_name(err_status));
            break;
    }
}

/* Zigbee task */
static void esp_zb_task(void *pvParameters)
{
    /* Initialize Zigbee stack */
    esp_zb_cfg_t zb_cfg = {
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED,
        .install_code_policy = g_zb_lib.install_code_policy,
        .nwk_cfg.zed_cfg = {
            .ed_timeout = ESP_ZB_ED_AGING_TIMEOUT_64MIN,
            .keep_alive = 3000,
        },
    };
    esp_zb_init(&zb_cfg);

    /* Create endpoint list */
    esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();

    /* Register all components as endpoints */
    for (int i = 0; i < g_zb_lib.num_components; i++) {
        zb_component_t *comp = &g_zb_lib.components[i];

        /* Determine device ID based on component type */
        uint16_t device_id;
        switch (comp->type) {
            case COMPONENT_SWITCH:
                device_id = ESP_ZB_HA_ON_OFF_SWITCH_DEVICE_ID;
                break;
            case COMPONENT_SENSOR_TEMP:
                device_id = ESP_ZB_HA_TEMPERATURE_SENSOR_DEVICE_ID;
                break;
            default:
                device_id = ESP_ZB_HA_CUSTOM_ATTR_DEVICE_ID;
                break;
        }

        esp_zb_endpoint_config_t endpoint_cfg = {
            .endpoint = comp->endpoint,
            .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
            .app_device_id = device_id,
            .app_device_version = 0,
        };

        esp_zb_cluster_list_t *cluster_list = create_clusters_for_component(comp);
        esp_zb_ep_list_add_ep(ep_list, cluster_list, endpoint_cfg);
        comp->registered = true;

        ESP_LOGI(TAG, "Registered endpoint %d for component '%s'", comp->endpoint, comp->name);
    }

    /* Register device */
    esp_zb_device_register(ep_list);
    esp_zb_core_action_handler_register(zb_action_handler);
    esp_zb_set_primary_network_channel_set(g_zb_lib.channel_mask);

    ESP_ERROR_CHECK(esp_zb_start(false));
    esp_zb_stack_main_loop();
}

/* Start Zigbee stack */
void zb_component_start(void)
{
    if (!g_zb_lib.initialized) {
        ESP_LOGE(TAG, "Library not initialized");
        return;
    }

    if (g_zb_lib.num_components == 0) {
        ESP_LOGW(TAG, "No components registered");
    }

    ESP_LOGI(TAG, "Starting Zigbee stack with %d component(s)", g_zb_lib.num_components);

    /* Create Zigbee task */
    xTaskCreate(esp_zb_task, "Zigbee_main", 4096, NULL, 5, NULL);
}
