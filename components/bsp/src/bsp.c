#include "bsp.h"
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"

esp_err_t bsp_init(void)
{
    esp_err_t err = bsp_rgb_led_init();
    if (err != ESP_OK) {
        return err;
    }

    err = bsp_servo_init();

    if (err != ESP_OK) {
        return err;
    }

    return ESP_OK;
}
