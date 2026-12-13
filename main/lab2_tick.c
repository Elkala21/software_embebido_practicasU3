/**
 * @file lab2_tick.c
 * @brief Lab 2: simultaneous superloop. LEDs and servos share the loop with a single short delay.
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
#define LAB2_RED_TOGGLE_MS      1000
#define LAB2_GREEN_TOGGLE_MS    5000
#define LAB2_BLUE_TOGGLE_MS     10000
/* Lab spec: 15 ms per degree, so a full 0-180-0 sweep takes ~5.4 s */
#define LAB2_SERVO_STEP_MS      15
/* 5 ms: greatest common divisor of 1000, 5000, 10000 and 15, so every time is a whole number of ticks */
#define LAB2_TICK_MS            5
/* Loops between two servo steps: 15 / 5 = 3 */
#define LAB2_SERVO_STEP_TICKS   (LAB2_SERVO_STEP_MS / LAB2_TICK_MS)
/* One degree per step, up from 0 to 180 and then down again */
#define LAB2_SERVO_UP_DEG       1
#define LAB2_SERVO_DOWN_DEG     (-1)
/* esp_timer works in microseconds and the log in milliseconds */
#define LAB2_US_PER_MS          1000
/* Format of every log line, with fixed column widths so they line up */
/**
 * @details Format specifiers:
 * - %-19s: text aligned to the left in 19 columns, the longest text ("servo 1 sweep START").
 * - %7lld: int64_t in 7 columns, enough for ~2.7 h of run time in ms.
 * - %4lld: int64_t in 4 columns for the drift, which is a small number.
 */
#define LAB2_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

/* Data of one LED: text to print and blink time */
typedef struct {
    const char  *on_text;
    uint32_t    toggle_ms;
} lab2_led_t;

/* Name shown in the serial monitor next to every message of this file */
static const char *TAG = "lab2";

/* Table with the data of the three LEDs, so one loop can handle all of them */
/**
 * @details The index is the LED channel: leds[BSP_RGB_LED_CHANNEL_RED] is the red LED.
 * [INDEX] = {...} is a designated initializer: it states which position is being filled, so
 * the table does not depend on the order of the lines. const: the data never changes.
 */
static const lab2_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.on_text = "led [red] ON",   .toggle_ms = LAB2_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.on_text = "led [green] ON", .toggle_ms = LAB2_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.on_text = "led [blue] ON",  .toggle_ms = LAB2_BLUE_TOGGLE_MS},
};

/* Table with the start message of each servo */
static const char *const servo_start_texts[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1 sweep START",
    [BSP_SERVO_2] = "servo 2 sweep START",
};

/* Superloop: every 5 ms checks which LEDs and servos have to act */
/**
 * @details Inputs: none, the times come from the constants and tables above.
 * Outputs: the LED and servo pins, and the messages in the serial monitor.
 *
 * Idea: nobody waits on their own. The loop repeats every 5 ms and counts its repetitions in
 * tick. Each element only acts when its time has come, so all of them seem to work at once.
 *
 * Variables:
 * - err: result of the last driver call.
 * - tick: number of loops completed; tick x 5 is the time the loop believes has passed.
 * - led_brightness: current state of each LED, 0 (off) or 255 (on).
 * - servo_angle_deg: current angle of each servo.
 * - servo_step_deg: direction of each servo, +1 going up or -1 going down.
 * - start_us: time at which the lab started; the real time is measured from it.
 *
 * How it works:
 * 1. LEDs: tick % (toggle time / 5) is 0 only when the elapsed ticks are a multiple of the
 *    LED time. Red: every 200 ticks (1 s). Green: every 1000 (5 s). Blue: every 2000 (10 s).
 *    If it is not 0, continue jumps to the next LED.
 * 2. Servos: the same check every 3 ticks (15 ms). They move one degree and change direction
 *    at 0 and 180.
 * 3. Waits 5 ms, adds 1 to tick and repeats.
 *
 * Expected times: red ON every 2 s, green every 10 s, blue every 20 s and a sweep every
 * 360 steps x 15 ms = 5400 ms. Lab 1 takes 5430 ms because it repeats positions 0 and 180.
 *
 * Why there is drift: the delay starts after the code has run, so one loop can last more than
 * 5 ms, mainly when several messages are printed. tick does not know about that extra time
 * and the error accumulates: drift = real time - ideal time.
 *
 * Functions used:
 * - esp_timer_get_time(): microseconds since boot as int64_t, like micros() in Arduino.
 * - vTaskDelay(): equivalent to delay(), in FreeRTOS ticks (not the tick variable).
 * - pdMS_TO_TICKS(): converts ms to FreeRTOS ticks. With CONFIG_FREERTOS_HZ=1000, 1 tick = 1 ms.
 * - ESP_LOGI(): prints an information message in the serial monitor.
 *
 * @return Only returns if a driver call fails, with its error code.
 */
esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;
    uint32_t tick = 0;
    uint8_t led_brightness[BSP_RGB_LED_CHANNEL_COUNT] = {0};
    int16_t servo_angle_deg[BSP_SERVO_COUNT] = {0};
    int16_t servo_step_deg[BSP_SERVO_COUNT] = {0};
    /* Starting time: the reference for every measurement */
    int64_t start_us = esp_timer_get_time();

    /* Superloop: repeats forever, once every 5 ms */
    while (true) {
        /* real: measured by the hardware timer; ideal: what the loop believes (ticks x tick time) */
        int64_t real_ms = (esp_timer_get_time() - start_us) / LAB2_US_PER_MS;
        /* Widened before multiplying so it can be subtracted from real_ms */
        int64_t ideal_ms = (int64_t)tick * LAB2_TICK_MS;

        /* LEDs: each one only acts when the elapsed ticks reach a multiple of its toggle time */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            /* Not its time yet: go to the next LED */
            if ((tick % (leds[channel].toggle_ms / LAB2_TICK_MS)) != 0) {
                continue;
            }

            /* MAX - current flips the LED between 0 (off) and MAX (on) */
            led_brightness[channel] = BSP_RGB_LED_BRIGHTNESS_MAX - led_brightness[channel];
            err = bsp_rgb_led_set_channel(channel, led_brightness[channel]);

            if (err != ESP_OK) {
                return err;
            }

            /* Only the ON is printed, as the lab asks */
            if (led_brightness[channel] == BSP_RGB_LED_BRIGHTNESS_MAX) {
                ESP_LOGI(TAG, LAB2_LOG_FORMAT, leds[channel].on_text, real_ms, ideal_ms, real_ms - ideal_ms);
            }
        }

        /* Servos: both move one degree every LAB2_SERVO_STEP_TICKS, turning around at 0 and 180 */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            /* Not its time yet: go to the next servo */
            if ((tick % LAB2_SERVO_STEP_TICKS) != 0) {
                continue;
            }

            /* At 0 degrees a new sweep starts: print it and go up */
            if (servo_angle_deg[servo] == 0) {
                ESP_LOGI(TAG, LAB2_LOG_FORMAT, servo_start_texts[servo], real_ms, ideal_ms, real_ms - ideal_ms);
                servo_step_deg[servo] = LAB2_SERVO_UP_DEG;
            }

            /* At 180 degrees: go down */
            if (servo_angle_deg[servo] == BSP_SERVO_ANGLE_MAX_DEG) {
                servo_step_deg[servo] = LAB2_SERVO_DOWN_DEG;
            }

            /* Narrowing is safe: the turnarounds above keep the angle in 0-180 */
            err = bsp_servo_set_angle(servo, (uint8_t)servo_angle_deg[servo]);

            if (err != ESP_OK) {
                return err;
            }

            /* Angle for the next step */
            servo_angle_deg[servo] += servo_step_deg[servo];
        }

        /* The only delay: one loop lasts LAB2_TICK_MS plus the time the code above took */
        vTaskDelay(pdMS_TO_TICKS(LAB2_TICK_MS));
        tick++;
    }
}
