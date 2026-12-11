#ifndef BSP_RGB_LED_H
#define BSP_RGB_LED_H

#include <stdint.h>
#include "esp_err.h"

#define BSP_RGB_LED_BRIGHTNESS_MAX  UINT8_MAX

typedef enum {
    BSP_RGB_LED_CHANNEL_RED,
    BSP_RGB_LED_CHANNEL_GREEN,
    BSP_RGB_LED_CHANNEL_BLUE,
    BSP_RGB_LED_CHANNEL_COUNT,
} bsp_rgb_led_channel_t;

/*
 * Safe to call more than once: returns ESP_OK if already initialized.
 * Every channel starts off.
 */
esp_err_t bsp_rgb_led_init(void);

/*
 * brightness goes from 0 (off) to BSP_RGB_LED_BRIGHTNESS_MAX (fully on).
 * Returns ESP_ERR_INVALID_STATE if bsp_rgb_led_init() has not been called and
 * ESP_ERR_INVALID_ARG if channel is out of range (nothing is changed).
 */
esp_err_t bsp_rgb_led_set_channel(bsp_rgb_led_channel_t channel, uint8_t brightness);

#endif /* BSP_RGB_LED_H */
