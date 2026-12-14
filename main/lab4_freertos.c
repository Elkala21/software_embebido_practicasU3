/**
 * @file lab4_freertos.c
 * @brief Lab 4: one FreeRTOS task per LED and servo, with vTaskDelay or vTaskDelayUntil.
 */
#include "lab.h"
#include <stdbool.h>
#include <stdint.h>
#include "bsp_rgb_led.h"
#include "bsp_servo.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

/* Blink times from the lab spec: each LED stays on and then off for this long */
#define LAB4_RED_TOGGLE_MS      1000
#define LAB4_GREEN_TOGGLE_MS    5000
#define LAB4_BLUE_TOGGLE_MS     10000
/* Time between two LED ONs: one on time plus one off time */
#define LAB4_BLINK_TOGGLES      2
/* Lab spec: 15 ms per degree */
#define LAB4_SERVO_STEP_MS      15
/* Full 0-180-0 sweep: 180 steps up and 180 down = 5400 ms */
#define LAB4_SERVO_SWEEP_MS     (2 * BSP_SERVO_ANGLE_MAX_DEG * LAB4_SERVO_STEP_MS)
/* Memory reserved for each task: 4 KB, with margin for ESP_LOGI, which uses the most */
#define LAB4_TASK_STACK_BYTES   4096
/* Same priority for all: none is more important. 5 is above the main task (1) */
#define LAB4_TASK_PRIORITY      5
/* Wait for the next FreeRTOS tick, so both starting times are taken right after it */
#define LAB4_START_ALIGN_TICKS  1
/* esp_timer works in microseconds and the log in milliseconds */
#define LAB4_US_PER_MS          1000
/* Half a millisecond: added before dividing to round to the nearest ms */
#define LAB4_HALF_MS_US         500
/* Format of every log line, with fixed column widths so they line up */
/**
 * @details Format specifiers:
 * - %-19s: text aligned to the left in 19 columns, the longest text ("servo 1 sweep START").
 * - %7lld: int64_t in 7 columns, enough for ~2.7 h of run time in ms.
 * - %4lld: int64_t in 4 columns for the drift, which is a small number.
 */
#define LAB4_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

/* Data that a LED task receives: task name, text to print, blink time and color */
typedef struct {
    const char              *task_name;
    const char              *on_text;
    uint32_t                toggle_ms;
    bsp_rgb_led_channel_t   channel;
} lab4_led_t;

/* Data that a servo task receives: task name, text to print and which servo it moves */
typedef struct {
    const char      *task_name;
    const char      *start_text;
    bsp_servo_id_t  id;
} lab4_servo_t;

/* Name shown in the serial monitor next to every message of this file */
static const char *TAG = "lab4";

/* Table with the data of each LED task */
/**
 * @details Each task receives a pointer to its own row, so the three tasks share one function.
 * The table is static: it must still exist while the tasks run, after lab_run() has ended.
 */
static const lab4_led_t leds[BSP_RGB_LED_CHANNEL_COUNT] = {
    [BSP_RGB_LED_CHANNEL_RED] = {
        .task_name  = "led_red",
        .on_text    = "led [red] ON",
        .toggle_ms  = LAB4_RED_TOGGLE_MS,
        .channel    = BSP_RGB_LED_CHANNEL_RED,
    },
    [BSP_RGB_LED_CHANNEL_GREEN] = {
        .task_name  = "led_green",
        .on_text    = "led [green] ON",
        .toggle_ms  = LAB4_GREEN_TOGGLE_MS,
        .channel    = BSP_RGB_LED_CHANNEL_GREEN,
    },
    [BSP_RGB_LED_CHANNEL_BLUE] = {
        .task_name  = "led_blue",
        .on_text    = "led [blue] ON",
        .toggle_ms  = LAB4_BLUE_TOGGLE_MS,
        .channel    = BSP_RGB_LED_CHANNEL_BLUE,
    },
};

/* Table with the data of each servo task */
static const lab4_servo_t servos[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = {.task_name = "servo_1", .start_text = "servo 1 sweep START", .id = BSP_SERVO_1},
    [BSP_SERVO_2] = {.task_name = "servo_2", .start_text = "servo 2 sweep START", .id = BSP_SERVO_2},
};

/* Starting time of the lab, in FreeRTOS ticks and in microseconds; shared by every task */
static TickType_t start_tick = 0;
static int64_t start_us = 0;

/* Prints an event with its real time, its ideal time and the difference */
/**
 * @details drift = real - ideal: how late the event is.
 * Adding 500 us before dividing rounds to the nearest ms, because an integer division cuts
 * the decimals (5399.99 would be 5399).
 *
 * @param[in] text Text of the event.
 * @param[in] ideal_ms Time at which the event should happen, in ms since the start.
 */
static void print_event(const char *text, int64_t ideal_ms)
{
    /* Time since the start, rounded to ms */
    int64_t elapsed_us = esp_timer_get_time() - start_us;
    int64_t real_ms = (elapsed_us + LAB4_HALF_MS_US) / LAB4_US_PER_MS;

    ESP_LOGI(TAG, LAB4_LOG_FORMAT, text, real_ms, ideal_ms, real_ms - ideal_ms);
}

/* Waits with the function selected in menuconfig */
/**
 * @details Both functions put only this task to sleep; the CPU runs the others meanwhile.
 * - vTaskDelay(): waits the full time from the moment it is called. If the task was late, it
 *   stays late (like previous = current in lab 3).
 * - vTaskDelayUntil(): waits until last wake + time. If the task was late, the wait is shorter
 *   and it returns to its ideal time (like previous = previous + interval in lab 3).
 *
 * #if is resolved when compiling: only the selected function ends up in the program.
 * pdMS_TO_TICKS() converts ms to FreeRTOS ticks; with CONFIG_FREERTOS_HZ=1000, 1 tick = 1 ms.
 *
 * @param[in,out] last_wake_tick Ideal time of the last wake-up. vTaskDelayUntil() reads it and
 * updates it; vTaskDelay() does not use it.
 * @param[in] time_ms Time to wait.
 */
static void wait_ms(TickType_t *last_wake_tick, uint32_t time_ms)
{
#if CONFIG_LAB_4_VTASKDELAY
    vTaskDelay(pdMS_TO_TICKS(time_ms));
#endif

#if CONFIG_LAB_4_VTASKDELAYUNTIL
    vTaskDelayUntil(last_wake_tick, pdMS_TO_TICKS(time_ms));
#endif
}

/* Task of one LED: on, wait, off, wait, forever */
/**
 * @details The same function runs three times, once per LED, each with its own variables.
 * It is written like lab 1, but here the wait only stops this LED.
 *
 * - led: row of the leds table that belongs to this task.
 * - last_wake_tick: starts at start_tick, the same reference for every task.
 * - ideal_ms: time at which the next ON should happen; it grows by one full blink per loop.
 *
 * ESP_ERROR_CHECK(): a task cannot return an error, so if the call fails it prints the error
 * and restarts the board.
 *
 * @param[in] arg Pointer to a lab4_led_t. It is void * because FreeRTOS requires it, so any
 * type of data can be passed.
 */
static void led_task(void *arg)
{
    const lab4_led_t *led = arg;
    TickType_t last_wake_tick = start_tick;
    int64_t ideal_ms = 0;

    while (true) {
        /* Turn the LED on and print it */
        ESP_ERROR_CHECK(bsp_rgb_led_set_channel(led->channel, BSP_RGB_LED_BRIGHTNESS_MAX));
        print_event(led->on_text, ideal_ms);
        /* Keep it on */
        wait_ms(&last_wake_tick, led->toggle_ms);

        /* Turn the LED off */
        ESP_ERROR_CHECK(bsp_rgb_led_set_channel(led->channel, 0));
        /* Keep it off */
        wait_ms(&last_wake_tick, led->toggle_ms);

        /* Ideal time of the next ON */
        ideal_ms = ideal_ms + (LAB4_BLINK_TOGGLES * led->toggle_ms);
    }
}

/* Task of one servo: 0 to 180 and back to 0, forever */
/**
 * @details The same function runs twice, once per servo.
 *
 * The way up covers 0 to 179 and the way back 180 to 1, so 0 and 180 are not repeated:
 * 360 steps x 15 ms = 5400 ms, the same as labs 2 and 3.
 *
 * @param[in] arg Pointer to a lab4_servo_t.
 */
static void servo_task(void *arg)
{
    const lab4_servo_t *servo = arg;
    TickType_t last_wake_tick = start_tick;
    int64_t ideal_ms = 0;

    while (true) {
        /* A new sweep starts */
        print_event(servo->start_text, ideal_ms);

        /* Way up: 0 to 179, one degree every 15 ms */
        for (uint8_t angle = 0; angle < BSP_SERVO_ANGLE_MAX_DEG; angle++) {
            ESP_ERROR_CHECK(bsp_servo_set_angle(servo->id, angle));
            wait_ms(&last_wake_tick, LAB4_SERVO_STEP_MS);
        }

        /* Way back: 180 to 1 */
        for (uint8_t angle = BSP_SERVO_ANGLE_MAX_DEG; angle > 0; angle--) {
            ESP_ERROR_CHECK(bsp_servo_set_angle(servo->id, angle));
            wait_ms(&last_wake_tick, LAB4_SERVO_STEP_MS);
        }

        /* Ideal time of the next sweep */
        ideal_ms = ideal_ms + LAB4_SERVO_SWEEP_MS;
    }
}

/* Takes the starting time and creates the five tasks */
/**
 * @details Inputs: none, the data comes from the tables above. Outputs: the five tasks, which
 * control the pins and print in the serial monitor.
 *
 * 1. Waits for the next tick and saves the starting time, the reference of every task.
 * 2. Creates one task per LED and one per servo.
 * 3. Deletes the current task: the five new ones keep working on their own.
 *
 * Parameters of xTaskCreate(): function of the task, name (for debugging), stack size in
 * bytes, data it receives (arg), priority and handle (NULL: not needed). It returns pdPASS
 * if there was enough memory.
 *
 * (void *) cast: the tables are const and xTaskCreate() expects a non-const pointer. It is
 * safe because the tasks only read the data.
 *
 * @return ESP_ERR_NO_MEM if a task cannot be created. Otherwise it does not return.
 */
esp_err_t lab_run(void)
{
    BaseType_t created = pdFAIL;

    /* Starting time: the reference for every measurement */
    vTaskDelay(LAB4_START_ALIGN_TICKS);
    start_tick = xTaskGetTickCount();
    start_us = esp_timer_get_time();

    /* One task per LED, each with its row of the table */
    for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
        created = xTaskCreate(led_task, leds[channel].task_name, LAB4_TASK_STACK_BYTES, (void *)&leds[channel],
                              LAB4_TASK_PRIORITY, NULL);

        if (created != pdPASS) {
            return ESP_ERR_NO_MEM;
        }
    }

    /* One task per servo */
    for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
        created = xTaskCreate(servo_task, servos[servo].task_name, LAB4_TASK_STACK_BYTES, (void *)&servos[servo],
                              LAB4_TASK_PRIORITY, NULL);

        if (created != pdPASS) {
            return ESP_ERR_NO_MEM;
        }
    }

    /* Delete this task (NULL = the current one); the five created ones keep running */
    vTaskDelete(NULL);

    /* Never reached: required because the function returns a value */
    return ESP_OK;
}
