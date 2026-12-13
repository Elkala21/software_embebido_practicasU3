#ifndef BSP_SERVO_H
#define BSP_SERVO_H

#include <stdint.h>
#include "esp_err.h"

#define BSP_SERVO_ANGLE_MAX_DEG     180

typedef enum {
    BSP_SERVO_1,
    BSP_SERVO_2,
    BSP_SERVO_COUNT,
} bsp_servo_id_t;

/*
 * Safe to call more than once: returns ESP_OK if already initialized.
 * Both servos move to 0 degrees as soon as it returns.
 */
esp_err_t bsp_servo_init(void);

/*
 * angle_deg goes from 0 to BSP_SERVO_ANGLE_MAX_DEG. Does not wait: the new
 * angle is applied when the next 20 ms servo period starts.
 * Returns ESP_ERR_INVALID_STATE if bsp_servo_init() has not been called and
 * ESP_ERR_INVALID_ARG if servo or angle_deg is out of range (nothing is changed).
 */
esp_err_t bsp_servo_set_angle(bsp_servo_id_t servo, uint8_t angle_deg);

#endif /* BSP_SERVO_H */
