#include "lab.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

#define LAB3_RED_TOGGLE_MS      1000
#define LAB3_GREEN_TOGGLE_MS    5000
#define LAB3_BLUE_TOGGLE_MS     10000
#define LAB3_SERVO_STEP_MS      15
#define LAB3_SERVO_UP_DEG       1
#define LAB3_SERVO_DOWN_DEG     (-1)
#define LAB3_US_PER_MS          1000
#define LAB3_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab3_led_t;

static const char *TAG = "lab3";

static const lab3_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB3_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB3_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB3_BLUE_TOGGLE_MS},
};

static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    int64_t led_previous_ms[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int64_t servo_previous_ms[BSP_SERVO_COUNT] = {0};
    uint8_t led_brightness[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int16_t servo_angle_deg[BSP_SERVO_COUNT] = {0};
    int16_t servo_step_deg[BSP_SERVO_COUNT] = {0};

    err = esp_task_wdt_deinit();

    if (err != ESP_OK) {
        return err;
    }

    int64_t start_us = esp_timer_get_time();

    while (true) {
        int64_t current_ms = (esp_timer_get_time() - start_us) / LAB3_US_PER_MS;

        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            if ((current_ms - led_previous_ms[channel]) < leds[channel].toggle_ms) {
                continue;
            }

            led_previous_ms[channel] += leds[channel].toggle_ms;
            led_brightness[channel] = BSP_RGB_LED_BRIGHTNESS_MAX - led_brightness[channel];
            err = bsp_rgb_led_set_channel(channel, led_brightness[channel]);

            if (err != ESP_OK) {
                return err;
            }

            if (led_brightness[channel] == BSP_RGB_LED_BRIGHTNESS_MAX) {
                ESP_LOGI(TAG, LAB3_LOG_FORMAT, leds[channel].on_text, current_ms, led_previous_ms[channel],
                         current_ms - led_previous_ms[channel]);
            }
        }

        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            if ((current_ms - servo_previous_ms[servo]) < LAB3_SERVO_STEP_MS) {
                continue;
            }

            servo_previous_ms[servo] += LAB3_SERVO_STEP_MS;

            if (servo_angle_deg[servo] == 0) {
                ESP_LOGI(TAG, LAB3_LOG_FORMAT, servo_start_texts[servo], current_ms, servo_previous_ms[servo],
                         current_ms - servo_previous_ms[servo]);
                servo_step_deg[servo] = LAB3_SERVO_UP_DEG;
            }

            if (servo_angle_deg[servo] == BSP_SERVO_ANGLE_MAX_DEG) {
                servo_step_deg[servo] = LAB3_SERVO_DOWN_DEG;
            }

            err = bsp_servo_set_angle(servo, (uint8_t)servo_angle_deg[servo]);

            if (err != ESP_OK) {
                return err;
            }

            servo_angle_deg[servo] += servo_step_deg[servo];
        }
    }
}
