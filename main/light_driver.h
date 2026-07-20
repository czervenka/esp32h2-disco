/*
 * Drives the onboard WS2812 RGB LED that acts as the bulb's light source.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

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
 * @brief Turn the light on or off, keeping the current color/brightness.
 */
void light_driver_set_power(bool power);

/**
 * @brief Set the light brightness.
 *
 * @param level Brightness level, 0 (off) to 255 (full brightness).
 */
void light_driver_set_level(uint8_t level);

/**
 * @brief Set the light color from CIE 1931 xy chromaticity coordinates.
 *
 * @param color_x CurrentX attribute value, 0..0xffff representing 0.0..1.0.
 * @param color_y CurrentY attribute value, 0..0xffff representing 0.0..1.0.
 */
void light_driver_set_color_xy(uint16_t color_x, uint16_t color_y);

#ifdef __cplusplus
}
#endif
