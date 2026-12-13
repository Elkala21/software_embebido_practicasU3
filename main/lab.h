/**
 * @file lab.h
 * @brief Common entry point of every lab.
 */
#ifndef LAB_H
#define LAB_H

#include "esp_err.h"

/* Runs the lab selected in menuconfig */
/**
 * @brief Runs the selected lab forever.
 *
 * @details Every lab source file defines this same function, but CMake only compiles the one
 * selected in menuconfig, so main.c does not change between labs.
 *
 * @pre bsp_init() must have returned ESP_OK.
 * @return Only returns if a BSP call fails, with the error code of that call.
 */
esp_err_t lab_run(void);

#endif /* LAB_H */
