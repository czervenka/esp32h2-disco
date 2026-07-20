#include "light_driver.h"

#include "esp_check.h"
#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "LIGHT_DRIVER";

#define LIGHT_STRIP_LED_COUNT  1
#define LIGHT_FULL_BRIGHTNESS  255

static led_strip_handle_t s_led_strip;

static void light_driver_apply(bool power)
{
    if (power) {
        ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, LIGHT_FULL_BRIGHTNESS, LIGHT_FULL_BRIGHTNESS, LIGHT_FULL_BRIGHTNESS));
        ESP_ERROR_CHECK(led_strip_refresh(s_led_strip));
    } else {
        ESP_ERROR_CHECK(led_strip_clear(s_led_strip));
    }
}

void light_driver_init(bool power)
{
    led_strip_config_t strip_config = {
        .strip_gpio_num = CONFIG_LIGHT_STRIP_GPIO,
        .max_leds = LIGHT_STRIP_LED_COUNT,
        .led_model = LED_MODEL_WS2812,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .flags.invert_out = false,
    };
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000, /* 10MHz */
        .flags.with_dma = false,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &s_led_strip));

    light_driver_apply(power);
    ESP_LOGI(TAG, "Light driver ready on GPIO%d, initial power=%s", CONFIG_LIGHT_STRIP_GPIO, power ? "on" : "off");
}

void light_driver_set_power(bool power)
{
    light_driver_apply(power);
}
