/**
 * @file bsp_servo.h
 * @brief Servo driver: moves each servo to an angle.
 */
#ifndef BSP_SERVO_H
#define BSP_SERVO_H

#include <stdint.h>
#include "esp_err.h"

/* Range of the SG90 servo: 0 to 180 degrees */
#define BSP_SERVO_ANGLE_MAX_DEG     180

/* Servos of the board; COUNT is the number of servos, used by loops and tables */
typedef enum {
    BSP_SERVO_1,
    BSP_SERVO_2,
    BSP_SERVO_COUNT,
} bsp_servo_id_t;

/* Prepares both servos and moves them to 0 degrees */
/**
 * @brief Configures the PWM of both servos. Safe to call more than once.
 *
 * @note Both servos move to 0 degrees as soon as it returns.
 * @return ESP_OK if it is ready (or already was), or the MCPWM error code.
 */
esp_err_t bsp_servo_init(void);

/* Moves one servo to an angle */
/**
 * @brief Sets the angle of one servo. Does not wait for the movement: the new angle is
 * applied when the next 20 ms servo period starts.
 *
 * @param[in] servo Servo to move.
 * @param[in] angle_deg From 0 to BSP_SERVO_ANGLE_MAX_DEG.
 * @return
 *  - ESP_OK: angle accepted.
 *  - ESP_ERR_INVALID_STATE: bsp_servo_init() has not been called.
 *  - ESP_ERR_INVALID_ARG: servo or angle_deg out of range, nothing is changed.
 */
esp_err_t bsp_servo_set_angle(bsp_servo_id_t servo, uint8_t angle_deg);

#endif /* BSP_SERVO_H */
