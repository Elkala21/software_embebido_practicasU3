#ifndef LAB_H
#define LAB_H

#include "esp_err.h"

/*
 * Implemented by the lab selected in menuconfig (one source file per lab).
 * Requires bsp_init(). Runs forever; it only returns if a BSP call fails.
 */
esp_err_t lab_run(void);

#endif /* LAB_H */
