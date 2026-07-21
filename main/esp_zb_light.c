/*
 * ESP32-H2-Zero Zigbee smart bulb.
 *
 * Joins a Zigbee network as a Home Automation Color Dimmable Light end
 * device and drives the board's onboard WS2812 LED in response to On/Off,
 * Level Control and Color Control cluster commands from the network
 * coordinator.
 */
#include "esp_zb_light.h"
#include "light_driver.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "nvs_flash.h"

/* Not pulled in by esp_zigbee_core.h/esp_zigbee_zcl_core.h, unlike the other
 * ZCL cluster headers, so it needs including explicitly. */
#include "zcl/esp_zigbee_zcl_power_config.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if !defined ZB_ED_ROLE
#error Define ZB_ED_ROLE in idf.py menuconfig to compile light (End Device) source code.
#endif

static const char *TAG = "ESP_ZB_LIGHT";

static void bdb_start_top_level_commissioning_cb(uint8_t mode_mask)
{
    ESP_RETURN_ON_FALSE(esp_zb_bdb_start_top_level_commissioning(mode_mask) == ESP_OK, , TAG,
                         "Failed to start Zigbee bdb commissioning");
}

void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = *p_sg_p;

    switch (sig_type) {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        ESP_LOGI(TAG, "Initialize Zigbee stack");
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
        break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err_status == ESP_OK) {
            ESP_LOGI(TAG, "Device started up in %s factory-reset mode",
                     esp_zb_bdb_is_factory_new() ? "" : "non");
            if (esp_zb_bdb_is_factory_new()) {
                ESP_LOGI(TAG, "Start network steering");
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
            } else {
                ESP_LOGI(TAG, "Device rebooted");
            }
        } else {
            ESP_LOGW(TAG, "%s failed with status: %s, retrying", esp_zb_zdo_signal_to_string(sig_type),
                      esp_err_to_name(err_status));
            esp_zb_scheduler_alarm((esp_zb_callback_t)bdb_start_top_level_commissioning_cb,
                                    ESP_ZB_BDB_MODE_INITIALIZATION, 1000);
        }
        break;
    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err_status == ESP_OK) {
            esp_zb_ieee_addr_t extended_pan_id;
            esp_zb_get_extended_pan_id(extended_pan_id);
            ESP_LOGI(TAG,
                     "Joined network successfully (Extended PAN ID: %02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x, "
                     "PAN ID: 0x%04hx, Channel:%d, Short Address: 0x%04hx)",
                     extended_pan_id[7], extended_pan_id[6], extended_pan_id[5], extended_pan_id[4],
                     extended_pan_id[3], extended_pan_id[2], extended_pan_id[1], extended_pan_id[0],
                     esp_zb_get_pan_id(), esp_zb_get_current_channel(), esp_zb_get_short_address());
        } else {
            ESP_LOGI(TAG, "Network steering was not successful (status: %s)", esp_err_to_name(err_status));
            esp_zb_scheduler_alarm((esp_zb_callback_t)bdb_start_top_level_commissioning_cb,
                                    ESP_ZB_BDB_MODE_NETWORK_STEERING, 1000);
        }
        break;
    case ESP_ZB_COMMON_SIGNAL_CAN_SLEEP:
        /* Zigbee stack has no pending work; let the radio/CPU drop into
         * light sleep until the next keep-alive poll or incoming command. */
        esp_zb_sleep_now();
        break;
    default:
        ESP_LOGI(TAG, "ZDO signal: %s (0x%x), status: %s", esp_zb_zdo_signal_to_string(sig_type), sig_type,
                 esp_err_to_name(err_status));
        break;
    }
}

static esp_err_t zb_attribute_handler(const esp_zb_zcl_set_attr_value_message_t *message)
{
    /* CurrentX/CurrentY arrive as separate attribute writes for a single
     * MoveToColor command; track the latest of each so a new color is only
     * applied once both coordinates are known. Seeded with the cluster's
     * own ZCL default values. */
    static uint16_t cur_color_x = ESP_ZB_ZCL_COLOR_CONTROL_CURRENT_X_DEF_VALUE;
    static uint16_t cur_color_y = ESP_ZB_ZCL_COLOR_CONTROL_CURRENT_Y_DEF_VALUE;

    ESP_RETURN_ON_FALSE(message, ESP_FAIL, TAG, "Empty message");
    ESP_RETURN_ON_FALSE(message->info.status == ESP_ZB_ZCL_STATUS_SUCCESS, ESP_ERR_INVALID_ARG, TAG,
                         "Received message: error status(%d)", message->info.status);
    ESP_LOGI(TAG, "Received message: endpoint(%d), cluster(0x%x), attribute(0x%x), data size(%d)",
             message->info.dst_endpoint, message->info.cluster, message->attribute.id, message->attribute.data.size);

    if (message->info.dst_endpoint != HA_ESP_LIGHT_ENDPOINT) {
        return ESP_OK;
    }

    if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ON_OFF &&
        message->attribute.id == ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID &&
        message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_BOOL) {
        bool light_state = *(bool *)message->attribute.data.value;
        ESP_LOGI(TAG, "Light sets to %s", light_state ? "On" : "Off");
        light_driver_set_power(light_state);
    } else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL &&
               message->attribute.id == ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID &&
               message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_U8) {
        uint8_t level = *(uint8_t *)message->attribute.data.value;
        ESP_LOGI(TAG, "Light level sets to %d", level);
        light_driver_set_level(level);
    } else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ANALOG_OUTPUT &&
               message->attribute.id == ESP_ZB_ZCL_ATTR_ANALOG_OUTPUT_PRESENT_VALUE_ID &&
               message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_SINGLE) {
        float gamma = *(float *)message->attribute.data.value;
        uint8_t gamma_x10 = (uint8_t)(gamma * 10.0f + 0.5f);
        ESP_LOGI(TAG, "Light gamma sets to %.1f", (double)gamma);
        light_driver_set_gamma(gamma_x10);
    } else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL &&
               message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_U16 &&
               (message->attribute.id == ESP_ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_X_ID ||
                message->attribute.id == ESP_ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_Y_ID)) {
        if (message->attribute.id == ESP_ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_X_ID) {
            cur_color_x = *(uint16_t *)message->attribute.data.value;
        } else {
            cur_color_y = *(uint16_t *)message->attribute.data.value;
        }
        ESP_LOGI(TAG, "Light color sets to (x=0x%04x, y=0x%04x)", cur_color_x, cur_color_y);
        light_driver_set_color_xy(cur_color_x, cur_color_y);
    }
    return ESP_OK;
}

static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    esp_err_t ret = ESP_OK;
    switch (callback_id) {
    case ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID:
        ret = zb_attribute_handler((esp_zb_zcl_set_attr_value_message_t *)message);
        break;
    default:
        ESP_LOGW(TAG, "Receive Zigbee action(0x%x) callback", callback_id);
        break;
    }
    return ret;
}

static void esp_zb_task(void *pvParameters)
{
    /* TEMPORARY: the endpoint's cluster/attribute layout changed (gamma
     * moved from a custom Level Control attribute to a new Analog Output
     * cluster), which leaves stale persisted ZCL data in the zb_storage
     * NVRAM partition on any device that already joined a network under
     * the old layout. Restoring that stale data crashes the stack on
     * startup. Force one NVRAM wipe to clear it, then remove this line. */
    esp_zb_nvram_erase_at_start(true);

    esp_zb_cfg_t zb_nwk_cfg = ESP_ZB_ZED_CONFIG();
    esp_zb_init(&zb_nwk_cfg);

    /* Battery-powered end device: let the radio/CPU light-sleep between
     * ED_KEEP_ALIVE polls instead of keeping the receiver on continuously
     * (ESP_ZB_COMMON_SIGNAL_CAN_SLEEP in esp_zb_app_signal_handler() is
     * where the stack is actually told to go to sleep). */
    esp_zb_sleep_enable(true);
    esp_zb_set_rx_on_when_idle(false);
    esp_zb_set_node_descriptor_power_source(false);

    esp_zb_color_dimmable_light_cfg_t light_cfg = ESP_ZB_DEFAULT_COLOR_DIMMABLE_LIGHT_CONFIG();
    esp_zb_cluster_list_t *cluster_list = esp_zb_color_dimmable_light_clusters_create(&light_cfg);

    float gamma = LIGHT_DEFAULT_GAMMA_X10 / 10.0f;
    float gamma_min = HA_ESP_LIGHT_GAMMA_MIN;
    float gamma_max = HA_ESP_LIGHT_GAMMA_MAX;
    esp_zb_analog_output_cluster_cfg_t gamma_cfg = {
        .out_of_service = false,
        .present_value = gamma,
        .status_flags = ESP_ZB_ZCL_ANALOG_OUTPUT_STATUS_FLAG_NORMAL,
    };
    esp_zb_attribute_list_t *gamma_cluster = esp_zb_analog_output_cluster_create(&gamma_cfg);
    ESP_ERROR_CHECK(esp_zb_analog_output_cluster_add_attr(gamma_cluster, ESP_ZB_ZCL_ATTR_ANALOG_OUTPUT_DESCRIPTION_ID,
                                                           (void *)HA_ESP_LIGHT_GAMMA_DESC));
    ESP_ERROR_CHECK(esp_zb_analog_output_cluster_add_attr(gamma_cluster, ESP_ZB_ZCL_ATTR_ANALOG_OUTPUT_MIN_PRESENT_VALUE_ID,
                                                           &gamma_min));
    ESP_ERROR_CHECK(esp_zb_analog_output_cluster_add_attr(gamma_cluster, ESP_ZB_ZCL_ATTR_ANALOG_OUTPUT_MAX_PRESENT_VALUE_ID,
                                                           &gamma_max));
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_analog_output_cluster(cluster_list, gamma_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));
    light_driver_set_gamma(LIGHT_DEFAULT_GAMMA_X10);

    /* Power Configuration cluster: tells coordinators (e.g. ZHA) this is a
     * battery-powered device and gives them a battery-level entity to show.
     * The board has no battery-voltage sense circuit today, so this reports
     * a fixed "unknown" value rather than a fabricated reading; wire up a
     * real ADC read here if/when the hardware supports it. */
    esp_zb_power_config_cluster_cfg_t power_cfg = {0};
    esp_zb_attribute_list_t *power_cluster = esp_zb_power_config_cluster_create(&power_cfg);
    uint8_t battery_percentage = HA_ESP_LIGHT_BATTERY_PERCENTAGE_UNKNOWN;
    ESP_ERROR_CHECK(esp_zb_cluster_add_attr(power_cluster, ESP_ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
                                             ESP_ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID,
                                             ESP_ZB_ZCL_ATTR_TYPE_U8,
                                             ESP_ZB_ZCL_ATTR_ACCESS_READ_ONLY | ESP_ZB_ZCL_ATTR_ACCESS_REPORTING,
                                             &battery_percentage));
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_power_config_cluster(cluster_list, power_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));

    esp_zb_ep_list_t *esp_zb_light_ep = esp_zb_ep_list_create();
    esp_zb_endpoint_config_t endpoint_config = {
        .endpoint = HA_ESP_LIGHT_ENDPOINT,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_id = ESP_ZB_HA_COLOR_DIMMABLE_LIGHT_DEVICE_ID,
        .app_device_version = 0,
    };
    ESP_ERROR_CHECK(esp_zb_ep_list_add_ep(esp_zb_light_ep, cluster_list, endpoint_config));

    esp_zb_device_register(esp_zb_light_ep);
    esp_zb_core_action_handler_register(zb_action_handler);
    esp_zb_set_primary_network_channel_set(ESP_ZB_PRIMARY_CHANNEL_MASK);
    ESP_ERROR_CHECK(esp_zb_start(false));
    esp_zb_stack_main_loop();
}

/* Lock the CPU at its default frequency (avoid dynamic frequency scaling
 * interacting unpredictably with Zigbee radio timing) while still allowing
 * light sleep whenever the Zigbee stack and FreeRTOS are both idle. */
static esp_err_t esp_pm_light_sleep_config(void)
{
    esp_pm_config_t pm_config = {
        .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .min_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .light_sleep_enable = true,
    };
    return esp_pm_configure(&pm_config);
}

void app_main(void)
{
    esp_zb_platform_config_t config = {
        .radio_config = ESP_ZB_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_ZB_DEFAULT_HOST_CONFIG(),
    };
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_zb_platform_config(&config));
    ESP_ERROR_CHECK(esp_pm_light_sleep_config());

    light_driver_init(LIGHT_DEFAULT_OFF);

    xTaskCreate(esp_zb_task, "Zigbee_main", 4096, NULL, 5, NULL);
}
