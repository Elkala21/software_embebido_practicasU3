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

#define LAB4_RED_TOGGLE_MS      1000
#define LAB4_GREEN_TOGGLE_MS    5000
#define LAB4_BLUE_TOGGLE_MS     10000
#define LAB4_BLINK_TOGGLES      2
#define LAB4_SERVO_STEP_MS      15
#define LAB4_SERVO_SWEEP_MS     (2 * BSP_SERVO_ANGLE_MAX_DEG * LAB4_SERVO_STEP_MS)
#define LAB4_TASK_STACK_BYTES   4096
#define LAB4_TASK_PRIORITY      5
#define LAB4_START_ALIGN_TICKS  1
#define LAB4_US_PER_MS          1000
#define LAB4_HALF_MS_US         500
#define LAB4_LOG_FORMAT         "%-19s | real %7lld ms | ideal %7lld ms | drift %4lld ms"

typedef struct {
    const char              *task_name;
    const char              *on_text;
    uint32_t                toggle_ms;
    bsp_rgb_led_channel_t   channel;
} lab4_led_t;

typedef struct {
    const char      *task_name;
    const char      *start_text;
    bsp_servo_id_t  id;
} lab4_servo_t;

static const char *TAG = "lab4";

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

static const lab4_servo_t servos[BSP_SERVO_COUNT] = {
    [BSP_SERVO_1] = {.task_name = "servo_1", .start_text = "servo 1 sweep START", .id = BSP_SERVO_1},
    [BSP_SERVO_2] = {.task_name = "servo_2", .start_text = "servo 2 sweep START", .id = BSP_SERVO_2},
};

static TickType_t start_tick = 0;
static int64_t start_us = 0;

static void print_event(const char *text, int64_t ideal_ms)
{
    int64_t elapsed_us = esp_timer_get_time() - start_us;
    int64_t real_ms = (elapsed_us + LAB4_HALF_MS_US) / LAB4_US_PER_MS;

    ESP_LOGI(TAG, LAB4_LOG_FORMAT, text, real_ms, ideal_ms, real_ms - ideal_ms);
}

static void wait_ms(TickType_t *last_wake_tick, uint32_t time_ms)
{
#if CONFIG_LAB_4_VTASKDELAY
    vTaskDelay(pdMS_TO_TICKS(time_ms));
#endif

#if CONFIG_LAB_4_VTASKDELAYUNTIL
    vTaskDelayUntil(last_wake_tick, pdMS_TO_TICKS(time_ms));
#endif
}

static void led_task(void *arg)
{
    const lab4_led_t *led = arg;
    TickType_t last_wake_tick = start_tick;
    int64_t ideal_ms = 0;

    while (true) {
        ESP_ERROR_CHECK(bsp_rgb_led_set_channel(led->channel, BSP_RGB_LED_BRIGHTNESS_MAX));
        print_event(led->on_text, ideal_ms);
        wait_ms(&last_wake_tick, led->toggle_ms);

        ESP_ERROR_CHECK(bsp_rgb_led_set_channel(led->channel, 0));
        wait_ms(&last_wake_tick, led->toggle_ms);

        ideal_ms = ideal_ms + (LAB4_BLINK_TOGGLES * led->toggle_ms);
    }
}

static void servo_task(void *arg)
{
    const lab4_servo_t *servo = arg;
    TickType_t last_wake_tick = start_tick;
    int64_t ideal_ms = 0;

    while (true) {
        print_event(servo->start_text, ideal_ms);

        for (uint8_t angle = 0; angle < BSP_SERVO_ANGLE_MAX_DEG; angle++) {
            ESP_ERROR_CHECK(bsp_servo_set_angle(servo->id, angle));
            wait_ms(&last_wake_tick, LAB4_SERVO_STEP_MS);
        }

        for (uint8_t angle = BSP_SERVO_ANGLE_MAX_DEG; angle > 0; angle--) {
            ESP_ERROR_CHECK(bsp_servo_set_angle(servo->id, angle));
            wait_ms(&last_wake_tick, LAB4_SERVO_STEP_MS);
        }

        ideal_ms = ideal_ms + LAB4_SERVO_SWEEP_MS;
    }
}

esp_err_t lab_run(void)
{
    BaseType_t created = pdFAIL;

    vTaskDelay(LAB4_START_ALIGN_TICKS);
    start_tick = xTaskGetTickCount();
    start_us = esp_timer_get_time();

    for (bsp_rgb_led_channel_t channel = 0; channel < BSP_RGB_LED_CHANNEL_COUNT; channel++) {
        created = xTaskCreate(led_task, leds[channel].task_name, LAB4_TASK_STACK_BYTES, (void *)&leds[channel],
                              LAB4_TASK_PRIORITY, NULL);

        if (created != pdPASS) {
            return ESP_ERR_NO_MEM;
        }
    }

    for (bsp_servo_id_t servo = 0; servo < BSP_SERVO_COUNT; servo++) {
        created = xTaskCreate(servo_task, servos[servo].task_name, LAB4_TASK_STACK_BYTES, (void *)&servos[servo],
                              LAB4_TASK_PRIORITY, NULL);

        if (created != pdPASS) {
            return ESP_ERR_NO_MEM;
        }
    }

    vTaskDelete(NULL);

    return ESP_OK;
}
