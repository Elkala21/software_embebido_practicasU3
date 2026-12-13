/**
 * @file lab1_sequential.c
 * @brief Lab 1: sequential superloop. LEDs and servos work one after another with blocking delays.
 */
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
/* esp_timer works in microseconds and the log in milliseconds */
#define LAB1_US_PER_MS          1000
/* Format of every log line, with fixed column widths so they line up */
/**
 * @details Format specifiers:
 * - %-19s: text aligned to the left in 19 columns, the longest text ("servo 1 sweep START").
 * - %7lld: int64_t in 7 columns, enough for ~2.7 h of run time in ms.
 * - %7lu: unsigned long in 7 columns. The UL suffix of the constants above makes the
 *   expected time match this type.
 */
#define LAB1_LOG_FORMAT         "%-19s | real %7lld ms | period %7lld ms | expected %7lu ms"

/* Data of one LED: text to print and blink time */
typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab1_led_t;

/* Name shown in the serial monitor next to every message of this file */
static const char *TAG = "lab1";

/* Table with the data of the three LEDs, so one loop can handle all of them */
/**
 * @details The index is the LED channel: leds[BSP_RGB_LED_CHANNEL_RED] is the red LED.
 * [INDEX] = {...} is a designated initializer: it states which position is being filled, so
 * the table does not depend on the order of the lines. const: the data never changes.
 */
static const lab1_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB1_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB1_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB1_BLUE_TOGGLE_MS},
};

/* Table with the start message of each servo */
static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

/* Superloop: red, green, blue, servo 1 and servo 2, always in that order */
/**
 * @details Inputs: none, the times come from the constants and tables above.
 * Outputs: the LED and servo pins, and the messages in the serial monitor.
 *
 * Variables:
 * - err: result of the last driver call.
 * - start_us: time at which the lab started; every other time is measured from it.
 * - now_ms: ms elapsed since the start.
 * - led_last_on_ms / servo_last_start_ms: last time each element started. Subtracting them
 *   from now_ms gives the real period.
 *
 * How it works:
 * 1. LED loop: turns one LED on, logs it, waits, turns it off, waits. The next LED does not
 *    start until the current one ends.
 * 2. Servo loop: logs the start, moves from 0 to 180 and back to 0, one degree every 15 ms.
 * 3. Repeats forever.
 *
 * Why every period is 42860 ms: each element waits for all the others.
 * LEDs: 2 x (1000 + 5000 + 10000) = 32000 ms. Servos: 2 x 5430 = 10860 ms.
 *
 * Functions used:
 * - esp_timer_get_time(): microseconds since boot as int64_t, like micros() in Arduino.
 * - vTaskDelay(): equivalent to delay(). It stops this task for a number of FreeRTOS ticks;
 *   the CPU could run other tasks, but the whole superloop is in this one, so it all waits.
 * - pdMS_TO_TICKS(): converts ms to ticks. With CONFIG_FREERTOS_HZ=1000, 1 tick = 1 ms.
 * - ESP_LOGI(): prints an information message in the serial monitor.
 *
 * @return Only returns if a driver call fails, with its error code.
 */
esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    int64_t now_ms = 0;
    /* Last time each element started; the first period is measured from the lab start */
    int64_t led_last_on_ms[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int64_t servo_last_start_ms[BSP_SERVO_COUNT] = {0};
    /* Starting time: the reference for every measurement */
    int64_t start_us = esp_timer_get_time();

    /* Superloop: repeats forever */
    while (true) {
        /* LEDs one after another: each one blocks the loop for two toggle times */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            /* Turn the LED on */
            err = bsp_rgb_led_set_channel(channel, BSP_RGB_LED_BRIGHTNESS_MAX);

            if (err != ESP_OK) {
                return err;
            }

            /* Measure the elapsed time and print: text, real time, real period, expected period */
            now_ms = (esp_timer_get_time() - start_us) / LAB1_US_PER_MS;
            ESP_LOGI(TAG, LAB1_LOG_FORMAT, leds[channel].on_text, now_ms, now_ms - led_last_on_ms[channel],
                     LAB1_BLINK_TOGGLES * leds[channel].toggle_ms);
            /* Save this time to calculate the next period */
            led_last_on_ms[channel] = now_ms;

            /* Keep it on */
            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
            /* Turn the LED off */
            err = bsp_rgb_led_set_channel(channel, 0);

            if (err != ESP_OK) {
                return err;
            }

            /* Keep it off */
            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
        }

        /* Servos one after another: each 0-180-0 sweep blocks the loop for ~5.4 s */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            /* Measure and print the start of the sweep */
            now_ms = (esp_timer_get_time() - start_us) / LAB1_US_PER_MS;
            ESP_LOGI(TAG, LAB1_LOG_FORMAT, servo_start_texts[servo], now_ms, now_ms - servo_last_start_ms[servo],
                     LAB1_SERVO_SWEEP_MS);
            /* Save this time to calculate the next period */
            servo_last_start_ms[servo] = now_ms;

            /* Way up: 0 to 180, one degree every 15 ms */
            for (int16_t angle = 0; angle <= BSP_SERVO_ANGLE_MAX_DEG; angle++) {
                err = bsp_servo_set_angle(servo, (uint8_t)angle);

                if (err != ESP_OK) {
                    return err;
                }

                vTaskDelay(pdMS_TO_TICKS(LAB1_SERVO_STEP_MS));
            }

            /* Way back: 180 to 0. int16_t because angle must reach -1 to end, which uint8_t cannot hold */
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
