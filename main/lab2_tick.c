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
#define LAB2_RED_TOGGLE_MS      1000
#define LAB2_GREEN_TOGGLE_MS    5000
#define LAB2_BLUE_TOGGLE_MS     10000
/* Lab spec: 15 ms per degree, so a full 0-180-0 sweep takes ~5.4 s */
#define LAB2_SERVO_STEP_MS      15
/* 5 ms: greatest common divisor of 1000, 5000, 10000 and 15, so every time is a whole number of ticks */
#define LAB2_TICK_MS            5
#define LAB2_SERVO_STEP_TICKS   (LAB2_SERVO_STEP_MS / LAB2_TICK_MS)
/* One degree per step, up from 0 to 180 and then down again */
#define LAB2_SERVO_UP_DEG       1
#define LAB2_SERVO_DOWN_DEG     (-1)
#define LAB2_US_PER_MS          1000
/*
 * Fixed column widths so every log line lines up: 19 = longest event text
 * ("servo 1 sweep START"), 7 digits = up to ~2.7 h of run time.
 */
#define LAB2_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab2_led_t;

static const char *TAG = "lab2";

static const lab2_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB2_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB2_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB2_BLUE_TOGGLE_MS},
};

static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    uint32_t tick = 0;
    uint8_t led_brightness[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int16_t servo_angle_deg[BSP_SERVO_COUNT] = {0};
    int16_t servo_step_deg[BSP_SERVO_COUNT] = {0};
    int64_t start_us = esp_timer_get_time();

    while (true) {
        /* real: measured by the hardware timer; ideal: what the loop believes (ticks x tick time) */
        int64_t real_ms = (esp_timer_get_time() - start_us) / LAB2_US_PER_MS;
        /* Widened before multiplying so it can be subtracted from real_ms */
        int64_t ideal_ms = (int64_t)tick * LAB2_TICK_MS;

        /* LEDs: each one only acts when the elapsed ticks reach a multiple of its toggle time */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            if ((tick % (leds[channel].toggle_ms / LAB2_TICK_MS)) != 0) {
                continue;
            }

            /* MAX - current flips the LED between 0 (off) and MAX (on) */
            led_brightness[channel] = BSP_RGB_LED_BRIGHTNESS_MAX - led_brightness[channel];
            err = bsp_rgb_led_set_channel(channel, led_brightness[channel]);

            if (err != ESP_OK) {
                return err;
            }

            if (led_brightness[channel] == BSP_RGB_LED_BRIGHTNESS_MAX) {
                ESP_LOGI(TAG, LAB2_LOG_FORMAT, leds[channel].on_text, real_ms, ideal_ms, real_ms - ideal_ms);
            }
        }

        /* Servos: both move one degree every LAB2_SERVO_STEP_TICKS, turning around at 0 and 180 */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            if ((tick % LAB2_SERVO_STEP_TICKS) != 0) {
                continue;
            }

            if (servo_angle_deg[servo] == 0) {
                ESP_LOGI(TAG, LAB2_LOG_FORMAT, servo_start_texts[servo], real_ms, ideal_ms, real_ms - ideal_ms);
                servo_step_deg[servo] = LAB2_SERVO_UP_DEG;
            }

            if (servo_angle_deg[servo] == BSP_SERVO_ANGLE_MAX_DEG) {
                servo_step_deg[servo] = LAB2_SERVO_DOWN_DEG;
            }

            /* Narrowing is safe: the turnarounds above keep the angle in 0-180 */
            err = bsp_servo_set_angle(servo, (uint8_t)servo_angle_deg[servo]);

            if (err != ESP_OK) {
                return err;
            }

            servo_angle_deg[servo] += servo_step_deg[servo];
        }

        /* The only delay: one loop lasts LAB2_TICK_MS plus the time the code above took */
        vTaskDelay(pdMS_TO_TICKS(LAB2_TICK_MS));
        tick++;
    }
}
