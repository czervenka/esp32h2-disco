/*
 * ESP32-H2-Zero Zigbee smart bulb - Zigbee end device configuration.
 */
#pragma once

#include "esp_zigbee_core.h"
#include "ha/esp_zigbee_ha_standard.h"

/* Zigbee configuration */
#define INSTALLCODE_POLICY_ENABLE  false                       /* enable the install code policy for security */
#define ED_AGING_TIMEOUT           ESP_ZB_ED_AGING_TIMEOUT_64MIN
#define ED_KEEP_ALIVE               3000                        /* milliseconds */
#define HA_ESP_LIGHT_ENDPOINT       10                          /* light bulb device endpoint */
#define ESP_ZB_PRIMARY_CHANNEL_MASK ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK

/* Attribute values in ZCL string format: first byte is the string length. */
#define MANUFACTURER_NAME "\x09" "Waveshare"
#define MODEL_IDENTIFIER  "\x0D" "ESP32H2-Disco"

#define ESP_ZB_ZED_CONFIG()                                    \
    {                                                           \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED,                   \
        .install_code_policy = INSTALLCODE_POLICY_ENABLE,       \
        .nwk_cfg.zed_cfg = {                                    \
            .ed_timeout = ED_AGING_TIMEOUT,                     \
            .keep_alive = ED_KEEP_ALIVE,                        \
        },                                                      \
    }

#define ESP_ZB_DEFAULT_RADIO_CONFIG()          \
    {                                            \
        .radio_mode = ZB_RADIO_MODE_NATIVE,      \
    }

#define ESP_ZB_DEFAULT_HOST_CONFIG()                       \
    {                                                        \
        .host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE, \
    }
