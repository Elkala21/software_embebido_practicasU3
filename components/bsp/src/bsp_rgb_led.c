#include "bsp_rgb_led.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_config.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_err.h"

typedef struct {
    gpio_num_t      gpio;
    ledc_channel_t  ledc_channel;
} bsp_rgb_led_output_t;

static bool initialized = false;

static const bsp_rgb_led_output_t outputs[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.gpio = BSP_RGB_LED_RED_GPIO,   .ledc_channel = BSP_RGB_LED_RED_LEDC_CHANNEL},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.gpio = BSP_RGB_LED_GREEN_GPIO, .ledc_channel = BSP_RGB_LED_GREEN_LEDC_CHANNEL},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.gpio = BSP_RGB_LED_BLUE_GPIO,  .ledc_channel = BSP_RGB_LED_BLUE_LEDC_CHANNEL},
};

static esp_err_t timer_configuration(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode         = BSP_RGB_LED_LEDC_SPEED_MODE,
        .duty_resolution    = BSP_RGB_LED_LEDC_RESOLUTION,
        .timer_num          = BSP_RGB_LED_LEDC_TIMER,
        .freq_hz            = BSP_RGB_LED_LEDC_FREQ_HZ,
        .clk_cfg            = LEDC_AUTO_CLK,
    };

    return ledc_timer_config(&timer_cfg);
}

static esp_err_t channel_configuration(bsp_rgb_led_channel_t channel)
{
    ledc_channel_config_t channel_cfg = {
        .gpio_num   = outputs[channel].gpio,
        .speed_mode = BSP_RGB_LED_LEDC_SPEED_MODE,
        .channel    = outputs[channel].ledc_channel,
        .timer_sel  = BSP_RGB_LED_LEDC_TIMER,
        .duty       = 0,
        .hpoint     = 0,
        .intr_type  = LEDC_INTR_DISABLE,
        .flags      = {
            .output_invert = BSP_RGB_LED_COMMON_ANODE,
        },
    };

    return ledc_channel_config(&channel_cfg);
}

static uint32_t brightness_to_duty(uint8_t brightness)
{
    /* Widened to 32 bits so the product cannot overflow before the division */
    return ((uint32_t)brightness * BSP_RGB_LED_LEDC_DUTY_MAX) / BSP_RGB_LED_BRIGHTNESS_MAX;
}

esp_err_t bsp_rgb_led_init(void)
{
    if (initialized == true) {
        return ESP_OK;
    }

    esp_err_t err = timer_configuration();
    if (err != ESP_OK) {
        return err;
    }

    for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
        err = channel_configuration(channel);

        if (err != ESP_OK) {
            return err;
        }
    }

    initialized = true;

    return ESP_OK;
}

esp_err_t bsp_rgb_led_set_channel(bsp_rgb_led_channel_t channel, uint8_t brightness)
{
    if (initialized == false) {
        return ESP_ERR_INVALID_STATE;
    }

    if (channel >= BSP_RGB_LED_CHANNEL_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = ledc_set_duty(BSP_RGB_LED_LEDC_SPEED_MODE, outputs[channel].ledc_channel,
                                  brightness_to_duty(brightness));
    if (err != ESP_OK) {
        return err;
    }

    return ledc_update_duty(BSP_RGB_LED_LEDC_SPEED_MODE, outputs[channel].ledc_channel);
}
