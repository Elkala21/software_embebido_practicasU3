/**
 * @file bsp.c
 * @brief Initializes all the hardware of the board.
 */
#include "bsp.h"
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"

/* Initializes the RGB LED and then the servos */
/**
 * @details Inputs: none. Output: the returned error code.
 *
 * It stops at the first driver that fails and returns its error, so main.c can report it.
 */
esp_err_t bsp_init(void)
{
    /* RGB LED */
    esp_err_t err = bsp_rgb_led_init();
    if (err != ESP_OK) {
        return err;
    }

    /* Servos */
    err = bsp_servo_init();

    if (err != ESP_OK) {
        return err;
    }

    return ESP_OK;
}
