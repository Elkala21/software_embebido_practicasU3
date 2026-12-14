/**
 * @file lab3_millis.c
 * @brief Lab 3: simultaneous superloop without delays. Each element watches the clock, as with millis().
 */
#include "lab.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

/* Blink times from the lab spec: each LED stays on and then off for this long */
#define LAB3_RED_TOGGLE_MS      1000
#define LAB3_GREEN_TOGGLE_MS    5000
#define LAB3_BLUE_TOGGLE_MS     10000
/* Lab spec: 15 ms per degree, so a full 0-180-0 sweep takes ~5.4 s */
#define LAB3_SERVO_STEP_MS      15
/* One degree per step, up from 0 to 180 and then down again */
#define LAB3_SERVO_UP_DEG       1
#define LAB3_SERVO_DOWN_DEG     (-1)
/* esp_timer works in microseconds and this lab in milliseconds */
#define LAB3_US_PER_MS          1000
/* Format of every log line, with fixed column widths so they line up */
/**
 * @details Format specifiers:
 * - %-19s: text aligned to the left in 19 columns, the longest text ("servo 1 sweep START").
 * - %7lld: int64_t in 7 columns, enough for ~2.7 h of run time in ms.
 * - %4lld: int64_t in 4 columns for the drift, which is a small number.
 */
#define LAB3_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

/* Data of one LED: text to print and blink time */
typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab3_led_t;

/* Name shown in the serial monitor next to every message of this file */
static const char *TAG = "lab3";

/* Table with the data of the three LEDs, so one loop can handle all of them */
/**
 * @details The index is the LED channel: leds[BSP_RGB_LED_CHANNEL_RED] is the red LED.
 * [INDEX] = {...} is a designated initializer: it states which position is being filled, so
 * the table does not depend on the order of the lines. const: the data never changes.
 */
static const lab3_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB3_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB3_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB3_BLUE_TOGGLE_MS},
};

/* Table with the start message of each servo */
static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

/* Superloop: reads the clock nonstop and checks which LEDs and servos have to act */
/**
 * @details Inputs: none, the times come from the constants and tables above.
 * Outputs: the LED and servo pins, and the messages in the serial monitor.
 *
 * Idea ("clock watcher"): nobody waits. The loop repeats as fast as it can, reads the time
 * and each element compares it with the last time it acted. It only acts if its interval
 * has passed.
 *
 * Variables:
 * - err: result of the last driver call.
 * - start_us: time at which the lab started; every other time is measured from it.
 * - current_ms: ms elapsed since the start, like currentMillis in the Arduino example.
 * - led_previous_ms / servo_previous_ms: ideal time of the last action of each element, like
 *   previousMillis in the Arduino example.
 * - led_brightness: current state of each LED, 0 (off) or 255 (on).
 * - servo_angle_deg: current angle of each servo.
 * - servo_step_deg: direction of each servo, +1 going up or -1 going down.
 *
 * How it works:
 * 1. Turns off the task watchdog.
 * 2. Reads the time once per loop, so every element uses the same value.
 * 3. LEDs: if current - previous is less than the interval, it is not time yet and continue
 *    jumps to the next LED. Otherwise the LED flips.
 * 4. Servos: the same check with 15 ms. They move one degree and change direction at 0 and 180.
 *
 * Why there is no drift: previous = previous + interval moves to the next ideal time (1000, 2000,
 * 3000...). If an action is a few ms late, the next one is still calculated from the ideal
 * time. With previous = current, as in the Arduino example, every delay would be carried over.
 *
 * Why the first LED ON is not at 0: each element waits for its first interval, as in the
 * Arduino example.
 *
 * Why the watchdog is turned off: it warns when a task keeps the CPU for more than 5 s without
 * letting the idle task run. Without delays this loop never releases the CPU, so it would warn
 * all the time. Cost of this technique: the CPU is always busy, even with nothing to do.
 *
 * Functions used:
 * - esp_timer_get_time(): microseconds since boot as int64_t. Divided by 1000 it is the
 *   equivalent of millis(), but with 64 bits it never overflows in practice (millis() does
 *   after ~50 days).
 * - esp_task_wdt_deinit(): turns off the task watchdog.
 * - ESP_LOGI(): prints an information message in the serial monitor.
 *
 * @return Only returns if a driver call fails, with its error code.
 */
esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    /* Last time each element acted */
    int64_t led_previous_ms[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int64_t servo_previous_ms[BSP_SERVO_COUNT] = {0};
    /* Current state of each element */
    uint8_t led_brightness[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int16_t servo_angle_deg[BSP_SERVO_COUNT] = {0};
    int16_t servo_step_deg[BSP_SERVO_COUNT] = {0};

    /* Turn off the task watchdog: without delays this loop never releases the CPU */
    err = esp_task_wdt_deinit();

    if (err != ESP_OK) {
        return err;
    }

    /* Starting time: the reference for every measurement */
    int64_t start_us = esp_timer_get_time();

    /* Superloop: repeats forever, as fast as it can */
    while (true) {
        /* Read the clock: ms since the start, like millis() */
        int64_t current_ms = (esp_timer_get_time() - start_us) / LAB3_US_PER_MS;

        /* LEDs: each one only acts when its interval has passed */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            /* Not its time yet: go to the next LED */
            if ((current_ms - led_previous_ms[channel]) < leds[channel].toggle_ms) {
                continue;
            }

            /* Advance to the ideal time, not to the current one, so delays do not accumulate */
            led_previous_ms[channel] = led_previous_ms[channel] + leds[channel].toggle_ms;
            /* MAX - current flips the LED between 0 (off) and MAX (on) */
            led_brightness[channel] = BSP_RGB_LED_BRIGHTNESS_MAX - led_brightness[channel];
            err = bsp_rgb_led_set_channel(channel, led_brightness[channel]);

            if (err != ESP_OK) {
                return err;
            }

            /* Only the ON is printed, as the lab asks */
            if (led_brightness[channel] == BSP_RGB_LED_BRIGHTNESS_MAX) {
                ESP_LOGI(TAG, LAB3_LOG_FORMAT, leds[channel].on_text, current_ms, led_previous_ms[channel],
                         current_ms - led_previous_ms[channel]);
            }
        }

        /* Servos: both move one degree every 15 ms, turning around at 0 and 180 */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            /* Not its time yet: go to the next servo */
            if ((current_ms - servo_previous_ms[servo]) < LAB3_SERVO_STEP_MS) {
                continue;
            }

            /* Advance to the ideal time, the same as the LEDs */
            servo_previous_ms[servo] = servo_previous_ms[servo] + LAB3_SERVO_STEP_MS;

            /* At 0 degrees a new sweep starts: print it and go up */
            if (servo_angle_deg[servo] == 0) {
                ESP_LOGI(TAG, LAB3_LOG_FORMAT, servo_start_texts[servo], current_ms, servo_previous_ms[servo],
                         current_ms - servo_previous_ms[servo]);
                servo_step_deg[servo] = LAB3_SERVO_UP_DEG;
            }

            /* At 180 degrees: go down */
            if (servo_angle_deg[servo] == BSP_SERVO_ANGLE_MAX_DEG) {
                servo_step_deg[servo] = LAB3_SERVO_DOWN_DEG;
            }

            /* Narrowing is safe: the turnarounds above keep the angle in 0-180 */
            err = bsp_servo_set_angle(servo, (uint8_t)servo_angle_deg[servo]);

            if (err != ESP_OK) {
                return err;
            }

            /* Angle for the next step */
            servo_angle_deg[servo] = servo_angle_deg[servo] + servo_step_deg[servo];
        }
    }
}
