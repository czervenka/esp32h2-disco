/*
 * ESP32-H2-Zero Zigbee smart bulb - Zigbee end device configuration.
 */
#pragma once

#include "esp_zigbee_core.h"
#include "ha/esp_zigbee_ha_standard.h"

/* Zigbee configuration */
#define INSTALLCODE_POLICY_ENABLE  false                       /* enable the install code policy for security */
#define ED_AGING_TIMEOUT           ESP_ZB_ED_AGING_TIMEOUT_64MIN
/* Light-sleeping end device: radio only wakes to poll its parent for
 * buffered commands once per ED_KEEP_ALIVE, so this interval trades off
 * average battery current against worst-case command latency. Raised from
 * the SDK's typical 3000ms default since an extra second or two of delay
 * turning the light on is acceptable here, for a meaningful cut in how
 * often the radio has to wake. */
#define ED_KEEP_ALIVE               5000                        /* milliseconds */
#define HA_ESP_LIGHT_ENDPOINT       10                          /* light bulb device endpoint */
#define ESP_ZB_PRIMARY_CHANNEL_MASK ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK

/* Gamma correction factor is exposed as an Analog Output cluster's
 * PresentValue (a float, in gamma units) rather than a custom attribute on
 * Level Control: ZCL has no standard attribute for it, and coordinators
 * generally don't surface unrecognized custom attributes as UI controls,
 * whereas Analog Output is a generic cluster that Home Assistant's ZHA
 * (and other coordinators) already know how to expose as an editable
 * number without any device-specific quirk. */
#define HA_ESP_LIGHT_GAMMA_MIN      1.0f
#define HA_ESP_LIGHT_GAMMA_MAX      4.0f
#define HA_ESP_LIGHT_GAMMA_DESC     "\x05" "Gamma"

/* ZCL Power Configuration's BatteryPercentageRemaining has no ADC reading to
 * back it yet (see esp_zb_task() in esp_zb_light.c), so report the spec's
 * "invalid/unknown" sentinel rather than a fabricated percentage. */
#define HA_ESP_LIGHT_BATTERY_PERCENTAGE_UNKNOWN 0xff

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
