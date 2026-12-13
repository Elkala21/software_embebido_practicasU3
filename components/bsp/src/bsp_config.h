/**
 * @file bsp_config.h
 * @brief Pins and settings of the board. Private to the bsp component.
 */
#ifndef BSP_CONFIG_H
#define BSP_CONFIG_H

#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/ledc.h"

/* RGB LED pins */
/**
 * @details laboratorio2 breadboard wiring with green and blue swapped (R=13, G=14, B=12).
 * GPIO12 is a strapping pin (flash voltage select). With a common cathode LED the channel
 * can only pull it low, which selects 3.3 V flash, the DevKit default.
 */
#define BSP_RGB_LED_RED_GPIO                GPIO_NUM_13
#define BSP_RGB_LED_GREEN_GPIO              GPIO_NUM_14
#define BSP_RGB_LED_BLUE_GPIO               GPIO_NUM_12

/* One PWM channel per color, so each one has its own brightness */
#define BSP_RGB_LED_RED_LEDC_CHANNEL        LEDC_CHANNEL_0
#define BSP_RGB_LED_GREEN_LEDC_CHANNEL      LEDC_CHANNEL_1
#define BSP_RGB_LED_BLUE_LEDC_CHANNEL       LEDC_CHANNEL_2

/* Low speed mode: the only LEDC mode available on every ESP32 variant */
#define BSP_RGB_LED_LEDC_SPEED_MODE         LEDC_LOW_SPEED_MODE
/* One timer shared by the three channels: all colors need the same frequency */
#define BSP_RGB_LED_LEDC_TIMER              LEDC_TIMER_0
/* 5 kHz: far above the ~100 Hz the eye can perceive as flicker */
#define BSP_RGB_LED_LEDC_FREQ_HZ            5000
/* 8 bits: 256 duty steps, matching the 0-255 brightness range 1:1 */
#define BSP_RGB_LED_LEDC_RESOLUTION         LEDC_TIMER_8_BIT
/* Largest duty: 2^8 - 1 = 255 (1U << 8 is 2^8) */
#define BSP_RGB_LED_LEDC_DUTY_MAX           ((1U << BSP_RGB_LED_LEDC_RESOLUTION) - 1U)

/* false = common cathode (wired LED), true = common anode (LEDC inverts the PWM output) */
#define BSP_RGB_LED_COMMON_ANODE            false

/* Servo signal pins */
/**
 * @details Old laboratorio2 button pins, to reuse the breadboard wiring: output-capable, no
 * strapping or flash function, so they cannot affect boot.
 */
#define BSP_SERVO_1_GPIO                    GPIO_NUM_18
#define BSP_SERVO_2_GPIO                    GPIO_NUM_19

/* MCPWM unit used by the servos */
/**
 * @details MCPWM instead of LEDC: on the ESP32, ledc_update_duty() busy-waits until the
 * previous duty took effect (end of a 20 ms servo period), blocking the CPU ~25 ms per call.
 * MCPWM applies the new value at the next period without waiting.
 * Group 0 is enough: one operator has two comparators and two generators, one per servo.
 */
#define BSP_SERVO_MCPWM_GROUP               0
/* 1 MHz: 1 tick = 1 us, so the compare value is the pulse width in microseconds */
#define BSP_SERVO_MCPWM_RESOLUTION_HZ       1000000
/* 50 Hz (20 ms frame): standard refresh rate for analog servos like the SG90 */
#define BSP_SERVO_FREQ_HZ                   50
/* Counts in one period: 1000000 / 50 = 20000 counts = 20 ms */
#define BSP_SERVO_PERIOD_TICKS              (BSP_SERVO_MCPWM_RESOLUTION_HZ / BSP_SERVO_FREQ_HZ)

/* Pulse widths for 0 and 180 degrees */
/**
 * @details Defaults of the Arduino Servo library the lab references. The SG90 nominal
 * 1000-2000 us only covers ~90 degrees.
 */
#define BSP_SERVO_PULSE_MIN_US              544
#define BSP_SERVO_PULSE_MAX_US              2400

#endif /* BSP_CONFIG_H */
