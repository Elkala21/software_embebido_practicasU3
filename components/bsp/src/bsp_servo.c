#include "bsp_servo.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_config.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_err.h"

typedef struct {
    gpio_num_t      gpio;
    ledc_channel_t  ledc_channel;
} bsp_servo_output_t;

static bool initialized = false;

static const bsp_servo_output_t outputs[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = {.gpio = BSP_SERVO_1_GPIO, .ledc_channel = BSP_SERVO_1_LEDC_CHANNEL},
    [BSP_SERVO_2] = {.gpio = BSP_SERVO_2_GPIO, .ledc_channel = BSP_SERVO_2_LEDC_CHANNEL},
};

static esp_err_t timer_configuration(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode         = BSP_SERVO_LEDC_SPEED_MODE,
        .duty_resolution    = BSP_SERVO_LEDC_RESOLUTION,
        .timer_num          = BSP_SERVO_LEDC_TIMER,
        .freq_hz            = BSP_SERVO_LEDC_FREQ_HZ,
        .clk_cfg            = LEDC_AUTO_CLK,
    };

    return ledc_timer_config(&timer_cfg);
}

static esp_err_t channel_configuration(bsp_servo_id_t servo)
{
    ledc_channel_config_t channel_cfg = {
        .gpio_num   = outputs[servo].gpio,
        .speed_mode = BSP_SERVO_LEDC_SPEED_MODE,
        .channel    = outputs[servo].ledc_channel,
        .timer_sel  = BSP_SERVO_LEDC_TIMER,
        .duty       = 0,    /* no pulses: the servo holds still until the first command */
        .hpoint     = 0,
        .intr_type  = LEDC_INTR_DISABLE,
    };

    return ledc_channel_config(&channel_cfg);
}

static uint32_t angle_to_pulse_us(uint8_t angle_deg)
{
    /* Widened to 32 bits so the product cannot overflow before the division */
    return BSP_SERVO_PULSE_MIN_US
           + (((uint32_t)angle_deg * (BSP_SERVO_PULSE_MAX_US - BSP_SERVO_PULSE_MIN_US)) / BSP_SERVO_ANGLE_MAX_DEG);
}

static uint32_t pulse_to_duty(uint32_t pulse_us)
{
    /* Adding half a period before dividing rounds to the nearest tick instead of truncating */
    return ((pulse_us * BSP_SERVO_LEDC_TICKS_PER_PERIOD) + (BSP_SERVO_PERIOD_US / 2U)) / BSP_SERVO_PERIOD_US;
}

esp_err_t bsp_servo_init(void)
{
    if (initialized == true) {
        return ESP_OK;
    }

    esp_err_t err = timer_configuration();
    if (err != ESP_OK) {
        return err;
    }

    for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
        err = channel_configuration(servo);

        if (err != ESP_OK) {
            return err;
        }
    }

    initialized = true;

    return ESP_OK;
}

esp_err_t bsp_servo_set_angle(bsp_servo_id_t servo, uint8_t angle_deg)
{
    if (initialized == false) {
        return ESP_ERR_INVALID_STATE;
    }

    if ((servo >= BSP_SERVO_COUNT) || (angle_deg > BSP_SERVO_ANGLE_MAX_DEG)) {
        return ESP_ERR_INVALID_ARG;
    }

    uint32_t duty = pulse_to_duty(angle_to_pulse_us(angle_deg));

    esp_err_t err = ledc_set_duty(BSP_SERVO_LEDC_SPEED_MODE, outputs[servo].ledc_channel, duty);
    if (err != ESP_OK) {
        return err;
    }

    return ledc_update_duty(BSP_SERVO_LEDC_SPEED_MODE, outputs[servo].ledc_channel);
}
