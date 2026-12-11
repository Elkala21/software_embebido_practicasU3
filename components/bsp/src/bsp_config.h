#ifndef BSP_CONFIG_H
#define BSP_CONFIG_H

#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/ledc.h"

/*
 * RGB LED pins: same breadboard wiring as laboratorio2 (R=13, G=12, B=14).
 * GPIO12 is a strapping pin (flash voltage select). With a common cathode LED
 * the channel can only pull it low, which selects 3.3 V flash, the DevKit default.
 */
#define BSP_RGB_LED_RED_GPIO                GPIO_NUM_13
#define BSP_RGB_LED_GREEN_GPIO              GPIO_NUM_12
#define BSP_RGB_LED_BLUE_GPIO               GPIO_NUM_14

#define BSP_RGB_LED_RED_LEDC_CHANNEL        LEDC_CHANNEL_0
#define BSP_RGB_LED_GREEN_LEDC_CHANNEL      LEDC_CHANNEL_1
#define BSP_RGB_LED_BLUE_LEDC_CHANNEL       LEDC_CHANNEL_2

/* Low speed mode: the only LEDC mode available on every ESP32 variant */
#define BSP_RGB_LED_LEDC_SPEED_MODE         LEDC_LOW_SPEED_MODE
/*
 * One timer shared by the three channels: all colors need the same frequency.
 * A LEDC timer has a single frequency, so other PWM users need their own timer.
 */
#define BSP_RGB_LED_LEDC_TIMER              LEDC_TIMER_0
/* 5 kHz: far above the ~100 Hz the eye can perceive as flicker */
#define BSP_RGB_LED_LEDC_FREQ_HZ            5000
/* 8 bits: 256 duty steps, matching the 0-255 brightness range 1:1 */
#define BSP_RGB_LED_LEDC_RESOLUTION         LEDC_TIMER_8_BIT
#define BSP_RGB_LED_LEDC_DUTY_MAX           ((1U << BSP_RGB_LED_LEDC_RESOLUTION) - 1U)

/* false = common cathode (wired LED), true = common anode (LEDC inverts the PWM output) */
#define BSP_RGB_LED_COMMON_ANODE            false

#endif /* BSP_CONFIG_H */
