#include "lab.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Blink times from the lab spec: each LED stays on and then off for this long */
#define LAB1_RED_TOGGLE_MS      1000
#define LAB1_GREEN_TOGGLE_MS    5000
#define LAB1_BLUE_TOGGLE_MS     10000
/* Lab spec: 15 ms per degree, so a full 0-180-0 sweep takes ~5.4 s */
#define LAB1_SERVO_STEP_MS      15
/* Expected time between two LED ONs: one on time plus one off time */
#define LAB1_BLINK_TOGGLES      2UL
/* Expected time between two sweep starts: up and down pass of 181 positions each */
#define LAB1_SERVO_SWEEP_MS     (2UL * (BSP_SERVO_ANGLE_MAX_DEG + 1) * LAB1_SERVO_STEP_MS)
#define LAB1_US_PER_MS          1000
/*
 * Fixed column widths so every log line lines up: 19 = longest event text
 * ("servo 1 sweep START"), 7 digits = up to ~2.7 h of run time.
 */
#define LAB1_LOG_FORMAT         "%-19s | real %7lld ms | period %7lld ms | expected %7lu ms"

typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab1_led_t;

static const char *TAG = "lab1";

static const lab1_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB1_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB1_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB1_BLUE_TOGGLE_MS},
};

static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    int64_t now_ms = 0;
    /* Last time each element started; the first period is measured from the lab start */
    int64_t led_last_on_ms[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int64_t servo_last_start_ms[BSP_SERVO_COUNT] = {0};
    int64_t start_us = esp_timer_get_time();

    while (true) {
        /* LEDs one after another: each one blocks the CPU for two toggle times */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            err = bsp_rgb_led_set_channel(channel, BSP_RGB_LED_BRIGHTNESS_MAX);

            if (err != ESP_OK) {
                return err;
            }

            now_ms = (esp_timer_get_time() - start_us) / LAB1_US_PER_MS;
            ESP_LOGI(TAG, LAB1_LOG_FORMAT, leds[channel].on_text, now_ms, now_ms - led_last_on_ms[channel],
                     LAB1_BLINK_TOGGLES * leds[channel].toggle_ms);
            led_last_on_ms[channel] = now_ms;

            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
            err = bsp_rgb_led_set_channel(channel, 0);

            if (err != ESP_OK) {
                return err;
            }

            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
        }

        /* Servos one after another: each 0-180-0 sweep blocks the CPU for ~5.4 s */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            now_ms = (esp_timer_get_time() - start_us) / LAB1_US_PER_MS;
            ESP_LOGI(TAG, LAB1_LOG_FORMAT, servo_start_texts[servo], now_ms, now_ms - servo_last_start_ms[servo],
                     LAB1_SERVO_SWEEP_MS);
            servo_last_start_ms[servo] = now_ms;

            /* int16_t: the way back must reach -1 to end, which uint8_t cannot hold */
            for (int16_t angle = 0; angle <= BSP_SERVO_ANGLE_MAX_DEG; angle++) {
                err = bsp_servo_set_angle(servo, (uint8_t)angle);

                if (err != ESP_OK) {
                    return err;
                }

                vTaskDelay(pdMS_TO_TICKS(LAB1_SERVO_STEP_MS));
            }

            for (int16_t angle = BSP_SERVO_ANGLE_MAX_DEG; angle >= 0; angle--) {
                err = bsp_servo_set_angle(servo, (uint8_t)angle);

                if (err != ESP_OK) {
                    return err;
                }

                vTaskDelay(pdMS_TO_TICKS(LAB1_SERVO_STEP_MS));
            }
        }
    }
}
