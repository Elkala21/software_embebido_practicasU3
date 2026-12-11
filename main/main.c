#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "bsp.h"
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Temporary wiring check: each step lasts long enough to see it clearly */
#define MAIN_RGB_TEST_STEP_MS       500
/* 1 s: enough for an SG90 to cover 180 degrees (~0.3 s) and stay visibly still */
#define MAIN_SERVO_TEST_STEP_MS     1000
#define MAIN_SERVO_TEST_MID_DEG     (BSP_SERVO_ANGLE_MAX_DEG / 2)

static const char *TAG = "main";

static const uint8_t servo_test_angles[] = {0, MAIN_SERVO_TEST_MID_DEG, BSP_SERVO_ANGLE_MAX_DEG};

static esp_err_t rgb_led_self_test(void)
{
    for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
        esp_err_t err = bsp_rgb_led_set_channel(channel, BSP_RGB_LED_BRIGHTNESS_MAX);
        if (err != ESP_OK) {
            return err;
        }

        vTaskDelay(pdMS_TO_TICKS(MAIN_RGB_TEST_STEP_MS));
        err = bsp_rgb_led_set_channel(channel, 0);

        if (err != ESP_OK) {
            return err;
        }
    }

    return ESP_OK;
}

static esp_err_t servo_move_both(uint8_t angle_deg)
{
    for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
        esp_err_t err = bsp_servo_set_angle(servo, angle_deg);
        if (err != ESP_OK) {
            return err;
        }
    }

    return ESP_OK;
}

static esp_err_t servo_self_test(void)
{
    size_t angle_count = sizeof(servo_test_angles) / sizeof(servo_test_angles[0]);

    for (size_t i = 0; i < angle_count; i++) {
        ESP_LOGI(TAG, "servos to %u deg", servo_test_angles[i]);

        esp_err_t err = servo_move_both(servo_test_angles[i]);
        if (err != ESP_OK) {
            return err;
        }

        vTaskDelay(pdMS_TO_TICKS(MAIN_SERVO_TEST_STEP_MS));
    }

    return ESP_OK;
}

void app_main(void)
{
    esp_err_t err = bsp_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "bsp_init failed: %s", esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "practicasU3 started");

    while (true) {
        err = rgb_led_self_test();

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "RGB self test failed: %s", esp_err_to_name(err));
            return;
        }

        err = servo_self_test();

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "servo self test failed: %s", esp_err_to_name(err));
            return;
        }
    }
}
