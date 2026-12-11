#include "lab.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Blink times from the lab spec: each LED stays on and then off for this long */
#define LAB1_RED_TOGGLE_MS      1000
#define LAB1_GREEN_TOGGLE_MS    5000
#define LAB1_BLUE_TOGGLE_MS     10000
/* Lab spec: 15 ms per degree, so a full 0-180-0 sweep takes ~5.4 s */
#define LAB1_SERVO_STEP_MS      15

typedef struct {
    const char  *name;
    uint32_t    toggle_ms;
} lab1_led_t;

static const char *TAG = "lab1";

static const lab1_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED]   = {.name = "red",   .toggle_ms = LAB1_RED_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_GREEN] = {.name = "green", .toggle_ms = LAB1_GREEN_TOGGLE_MS},
    [BSP_RGB_LED_CHANNEL_BLUE]  = {.name = "blue",  .toggle_ms = LAB1_BLUE_TOGGLE_MS},
};

static const char *const servo_names[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = "servo 1",
    [BSP_SERVO_2] = "servo 2",
};

esp_err_t lab_run(void)
{
    esp_err_t err = ESP_OK;

    while (true) {
        /* LEDs one after another: each one blocks the CPU for two toggle times */
        for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
            err = bsp_rgb_led_set_channel(channel, BSP_RGB_LED_BRIGHTNESS_MAX);

            if (err != ESP_OK) {
                return err;
            }

            ESP_LOGI(TAG, "led [%s] ON", leds[channel].name);
            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
            err = bsp_rgb_led_set_channel(channel, 0);

            if (err != ESP_OK) {
                return err;
            }

            vTaskDelay(pdMS_TO_TICKS(leds[channel].toggle_ms));
        }

        /* Servos one after another: each 0-180-0 sweep blocks the CPU for ~5.4 s */
        for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
            ESP_LOGI(TAG, "%s sweep START", servo_names[servo]);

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
