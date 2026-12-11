#include <stdbool.h>
#include "bsp.h"
#include "bsp_rgb_led.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Temporary wiring check: each channel stays lit long enough to see it clearly */
#define MAIN_RGB_TEST_STEP_MS   500

static const char *TAG = "main";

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
    }
}
