idf_component_register(SRCS "src/bsp.c"
                            "src/bsp_rgb_led.c"
                            "src/bsp_servo.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "src"
                       PRIV_REQUIRES esp_driver_gpio
                                     esp_driver_ledc
                                     esp_driver_mcpwm)
