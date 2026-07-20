/*
 * Drives the onboard WS2812 RGB LED that acts as the bulb's light source.
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LIGHT_DEFAULT_ON  true
#define LIGHT_DEFAULT_OFF false

/**
 * @brief Initialize the onboard LED strip and set its initial power state.
 */
void light_driver_init(bool power);

/**
 * @brief Turn the light on (full white) or off.
 */
void light_driver_set_power(bool power);

#ifdef __cplusplus
}
#endif
