#include "bsp.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lab.h"

static const char *TAG = "main";

void app_main(void)
{
    esp_err_t err = bsp_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "bsp_init failed: %s", esp_err_to_name(err));
        return;
    }

    err = lab_run();
    ESP_LOGE(TAG, "lab stopped: %s", esp_err_to_name(err));
}
