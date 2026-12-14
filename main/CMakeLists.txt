# Only the lab selected in menuconfig is compiled, so every lab file can define lab_run()
set(srcs "main.c")

if(CONFIG_LAB_SELF_TEST)
    list(APPEND srcs "lab_self_test.c")
endif()

if(CONFIG_LAB_1)
    list(APPEND srcs "lab1_sequential.c")
endif()

if(CONFIG_LAB_2)
    list(APPEND srcs "lab2_tick.c")
endif()

if(CONFIG_LAB_3)
    list(APPEND srcs "lab3_millis.c")
endif()

if(CONFIG_LAB_4)
    list(APPEND srcs "lab4_freertos.c")
endif()

idf_component_register(SRCS ${srcs}
                       PRIV_REQUIRES bsp
                                     esp_system
                                     esp_timer
                                     log)
