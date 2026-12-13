#include "bsp_servo.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_config.h"
#include "driver/gpio.h"
#include "driver/mcpwm_prelude.h"
#include "esp_err.h"

static bool initialized = false;

static const gpio_num_t servo_gpios[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = BSP_SERVO_1_GPIO,
    [BSP_SERVO_2] = BSP_SERVO_2_GPIO,
};

/* One comparator per servo: its compare value is the pulse width of that servo */
static mcpwm_cmpr_handle_t comparators[BSP_SERVO_COUNT] = {NULL};

static uint32_t angle_to_pulse_us(uint8_t angle_deg)
{
    /* Widened to 32 bits so the product cannot overflow before the division */
    return BSP_SERVO_PULSE_MIN_US
           + (((uint32_t)angle_deg * (BSP_SERVO_PULSE_MAX_US - BSP_SERVO_PULSE_MIN_US)) / BSP_SERVO_ANGLE_MAX_DEG);
}

static esp_err_t timer_configuration(mcpwm_timer_handle_t *timer)
{
    mcpwm_timer_config_t timer_cfg = {
        .group_id       = BSP_SERVO_MCPWM_GROUP,
        .clk_src        = MCPWM_TIMER_CLK_SRC_DEFAULT,
        .resolution_hz  = BSP_SERVO_MCPWM_RESOLUTION_HZ,
        .period_ticks   = BSP_SERVO_PERIOD_TICKS,
        .count_mode     = MCPWM_TIMER_COUNT_MODE_UP,
    };

    return mcpwm_new_timer(&timer_cfg, timer);
}

static esp_err_t operator_configuration(mcpwm_timer_handle_t timer, mcpwm_oper_handle_t *oper)
{
    esp_err_t err = ESP_OK;
    mcpwm_operator_config_t operator_cfg = {
        .group_id = BSP_SERVO_MCPWM_GROUP,
    };

    err = mcpwm_new_operator(&operator_cfg, oper);

    if (err != ESP_OK) {
        return err;
    }

    return mcpwm_operator_connect_timer(*oper, timer);
}

static esp_err_t output_configuration(mcpwm_oper_handle_t oper, bsp_servo_id_t servo)
{
    esp_err_t err = ESP_OK;
    mcpwm_gen_handle_t generator = NULL;
    mcpwm_comparator_config_t comparator_cfg = {
        /* A new pulse width is applied when the next period starts, so setting it never waits */
        .flags.update_cmp_on_tez = true,
    };
    mcpwm_generator_config_t generator_cfg = {
        .gen_gpio_num = servo_gpios[servo],
    };

    err = mcpwm_new_comparator(oper, &comparator_cfg, &comparators[servo]);

    if (err != ESP_OK) {
        return err;
    }

    err = mcpwm_comparator_set_compare_value(comparators[servo], angle_to_pulse_us(0));

    if (err != ESP_OK) {
        return err;
    }

    err = mcpwm_new_generator(oper, &generator_cfg, &generator);

    if (err != ESP_OK) {
        return err;
    }

    /* The pulse: the pin goes high when the timer restarts at 0 and low when it reaches the compare value */
    err = mcpwm_generator_set_action_on_timer_event(generator,
            MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, MCPWM_TIMER_EVENT_EMPTY, MCPWM_GEN_ACTION_HIGH));

    if (err != ESP_OK) {
        return err;
    }

    return mcpwm_generator_set_action_on_compare_event(generator,
            MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, comparators[servo], MCPWM_GEN_ACTION_LOW));
}

esp_err_t bsp_servo_init(void)
{
    esp_err_t err = ESP_OK;
    mcpwm_timer_handle_t timer = NULL;
    mcpwm_oper_handle_t oper = NULL;

    if (initialized == true) {
        return ESP_OK;
    }

    err = timer_configuration(&timer);

    if (err != ESP_OK) {
        return err;
    }

    err = operator_configuration(timer, &oper);

    if (err != ESP_OK) {
        return err;
    }

    for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
        err = output_configuration(oper, servo);

        if (err != ESP_OK) {
            return err;
        }
    }

    err = mcpwm_timer_enable(timer);

    if (err != ESP_OK) {
        return err;
    }

    err = mcpwm_timer_start_stop(timer, MCPWM_TIMER_START_NO_STOP);

    if (err != ESP_OK) {
        return err;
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

    /* 1 timer tick = 1 us, so the pulse width in us is directly the compare value */
    return mcpwm_comparator_set_compare_value(comparators[servo], angle_to_pulse_us(angle_deg));
}
