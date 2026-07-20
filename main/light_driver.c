#include "light_driver.h"

#include "esp_check.h"
#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "LIGHT_DRIVER";

#define LIGHT_STRIP_LED_COUNT  1
#define LIGHT_FULL_BRIGHTNESS  255

static led_strip_handle_t s_led_strip;
static bool    s_power = false;
static uint8_t s_level = LIGHT_FULL_BRIGHTNESS;
static uint8_t s_red   = LIGHT_FULL_BRIGHTNESS;
static uint8_t s_green = LIGHT_FULL_BRIGHTNESS;
static uint8_t s_blue  = LIGHT_FULL_BRIGHTNESS;

static void light_driver_apply(void)
{
    if (s_power) {
        uint8_t red   = (uint16_t)s_red * s_level / LIGHT_FULL_BRIGHTNESS;
        uint8_t green = (uint16_t)s_green * s_level / LIGHT_FULL_BRIGHTNESS;
        uint8_t blue  = (uint16_t)s_blue * s_level / LIGHT_FULL_BRIGHTNESS;
        ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, red, green, blue));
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

    s_power = power;
    light_driver_apply();
    ESP_LOGI(TAG, "Light driver ready on GPIO%d, initial power=%s", CONFIG_LIGHT_STRIP_GPIO, power ? "on" : "off");
}

void light_driver_set_power(bool power)
{
    s_power = power;
    light_driver_apply();
}

void light_driver_set_level(uint8_t level)
{
    s_level = level;
    light_driver_apply();
}

void light_driver_set_color_xy(uint16_t color_x, uint16_t color_y)
{
    /* CIE 1931 xyY -> XYZ -> linear sRGB, assuming Y = 1 (full luminance;
     * overall brightness is applied separately via s_level). */
    float x = (float)color_x / 65535.0f;
    float y = (float)color_y / 65535.0f;
    if (y < 0.00001f) {
        y = 0.00001f;
    }
    float capital_x = x / y;
    float capital_y = 1.0f;
    float capital_z = (1.0f - x - y) / y;

    float red_f = -0.969256f * capital_x + 1.875992f * capital_y + 0.041556f * capital_z;
    float green_f   = 3.240479f * capital_x - 1.537150f * capital_y - 0.498535f * capital_z;
    float blue_f  = 0.055648f * capital_x - 0.204043f * capital_y + 1.057311f * capital_z;

    if (red_f < 0.0f)   red_f = 0.0f;
    if (green_f < 0.0f) green_f = 0.0f;
    if (blue_f < 0.0f)  blue_f = 0.0f;
    if (red_f > 1.0f)   red_f = 1.0f;
    if (green_f > 1.0f) green_f = 1.0f;
    if (blue_f > 1.0f)  blue_f = 1.0f;

    s_red   = (uint8_t)(red_f * LIGHT_FULL_BRIGHTNESS);
    s_green = (uint8_t)(green_f * LIGHT_FULL_BRIGHTNESS);
    s_blue  = (uint8_t)(blue_f * LIGHT_FULL_BRIGHTNESS);
    light_driver_apply();
}
