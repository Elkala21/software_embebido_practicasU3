/**
 * @file main.c
 * @brief Program entry point: prepares the board and starts the lab selected in menuconfig.
 */
#include "bsp.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lab.h"

/* Name shown in the serial monitor next to every message of this file */
static const char *TAG = "main";

/* Entry point: initializes the hardware and runs the lab */
/**
 * @details ESP-IDF calls app_main() from its own FreeRTOS task (the "main" task) once the
 * system has booted. It plays the role of setup() in Arduino; loop() is the while (true)
 * inside lab_run().
 *
 * Inputs: none. Outputs: none, errors are only reported in the serial monitor.
 *
 * How it works:
 * 1. bsp_init() configures the RGB LED and the servos. If it fails there is nothing to
 *    control, so the error is logged and the program ends.
 * 2. lab_run() never returns while everything works. Reaching the last line means that a
 *    driver call failed.
 *
 * esp_err_to_name() converts the numeric error code into text, e.g. "ESP_ERR_INVALID_ARG".
 */
void app_main(void)
{
    /* Configure the LED and servo outputs */
    esp_err_t err = bsp_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "bsp_init failed: %s", esp_err_to_name(err));
        return;
    }

    /* Run the lab forever; it only comes back on error */
    err = lab_run();
    ESP_LOGE(TAG, "lab stopped: %s", esp_err_to_name(err));
}
