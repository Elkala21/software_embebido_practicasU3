# Prácticas de la Unidad 3: del superloop a FreeRTOS

Cuatro laboratorios que resuelven **el mismo problema** con técnicas distintas en un ESP32 con ESP-IDF, para comparar cómo maneja el tiempo cada una.

| Elemento | Comportamiento pedido | Periodo ideal |
|---|---|---|
| LED rojo | 1 s encendido y 1 s apagado | 2000 ms |
| LED verde | 5 s encendido y 5 s apagado | 10000 ms |
| LED azul | 10 s encendido y 10 s apagado | 20000 ms |
| Servos 1 y 2 | De 0° a 180° y de regreso, 15 ms por grado | 5400 ms |

Cada encendido de un LED y cada inicio de barrido se muestra en el monitor serie (115200 baudios).

- [Cambiar de laboratorio](#cambiar-de-laboratorio)
- [Los cuatro laboratorios](#los-cuatro-laboratorios)
- [Gráficas de tiempo ideal](#gráficas-de-tiempo-ideal)
- [Comparación](#comparación)
- [Arquitectura del programa](#arquitectura-del-programa)
- [Conexiones](#conexiones)

## Cambiar de laboratorio

Se necesita ESP-IDF v5.5. Los comandos se ejecutan en una terminal de ESP-IDF, en la carpeta del proyecto. Cambia `COM7` por el puerto de tu placa.

### Opción 1: desde `main` (recomendada)

La rama `main` contiene los cuatro laboratorios. Solo hay que elegir cuál se compila:

```bash
git clone https://github.com/Elkala21/software_embebido_practicasU3.git
cd software_embebido_practicasU3

idf.py menuconfig              # practicasU3 -> Lab to build
idf.py -p COM7 flash monitor   # Ctrl+] para salir del monitor
```

En el laboratorio 4, el mismo menú permite elegir entre `vTaskDelay` y `vTaskDelayUntil` (*Lab 4: delay function*).

### Opción 2: ver la versión entregada de cada laboratorio

Cada laboratorio terminado tiene un tag de git: `lab1`, `lab2`, `lab3` y `lab4`.

```bash
git tag                        # ver los tags disponibles
git switch --detach lab2       # ir a la versión del laboratorio 2
idf.py menuconfig              # practicasU3 -> Lab to build -> Lab 2
idf.py -p COM7 flash monitor

git switch main                # regresar a la versión más reciente
```

> **Importante:** git no cambia el laboratorio que se compila. Esa elección se guarda en `sdkconfig`, que no forma parte del repositorio. Después de cambiar de tag hay que elegir el laboratorio en `menuconfig`; si nunca se ha elegido uno, se compila *Self test*, una prueba de conexiones.

### Sin git: descargar el ZIP

El ZIP de GitHub contiene los archivos de una sola versión, sin los tags, así que no permite usar `git switch`. Hay dos formas de usarlo:

- **Todos los laboratorios:** en la página del repositorio, *Code -> Download ZIP* descarga `main`. El laboratorio se elige en `menuconfig`, como en la opción 1.
- **La versión de un laboratorio:** en el selector de ramas (donde dice `main`), abre la pestaña *Tags*, elige por ejemplo `lab2` y descarga el ZIP desde ahí. También hay que elegir el laboratorio en `menuconfig`.

## Los cuatro laboratorios

### Laboratorio 1: superloop secuencial

Archivo: [`main/lab1_sequential.c`](main/lab1_sequential.c)

```text
enciende rojo -> espera -> apaga rojo -> espera -> verde -> azul -> servo 1 -> servo 2 -> repite
```

Cada elemento trabaja cuando termina el anterior. Cada espera detiene todo el programa, así que el periodo de **todos** es la suma de todos los tiempos: 32000 ms de LEDs + 10860 ms de servos = 42860 ms.

### Laboratorio 2: superloop con un solo delay

Archivo: [`main/lab2_tick.c`](main/lab2_tick.c)

```text
¿le toca a alguien? -> actúa -> espera 5 ms -> contador + 1 -> repite
```

El programa da una vuelta cada 5 ms y cuenta las vueltas. Cada elemento actúa cuando el contador llega a un múltiplo de su tiempo, por lo que todos parecen trabajar a la vez.

Su limitación es que la espera de 5 ms empieza *después* de ejecutar el código. Si una vuelta tarda más, por ejemplo al imprimir varios mensajes, el contador no se entera y el retraso se acumula.

### Laboratorio 3: revisar el reloj

Archivo: [`main/lab3_millis.c`](main/lab3_millis.c)

```text
lee el reloj -> ¿ya pasó el intervalo de alguien? -> actúa -> repite sin esperar
```

Es la técnica de `millis()` de Arduino; en ESP-IDF se usa `esp_timer_get_time()`. Cada elemento recuerda cuándo debía actuar y calcula la siguiente hora a partir de esa hora ideal, no de la real, así que un retraso no pasa a la siguiente acción.

A cambio, el programa nunca suelta el procesador. Por eso fue necesario desactivar el *watchdog* de tareas, que avisa cuando una tarea lo acapara.

### Laboratorio 4: tareas de FreeRTOS

Archivo: [`main/lab4_freertos.c`](main/lab4_freertos.c)

```text
tarea rojo:     enciende -> espera -> apaga -> espera -> repite
tarea verde:    enciende -> espera -> apaga -> espera -> repite
tarea azul:     enciende -> espera -> apaga -> espera -> repite
tarea servo 1:  avanza un grado -> espera -> repite
tarea servo 2:  avanza un grado -> espera -> repite
```

Cada elemento es una tarea independiente. El código de cada una es tan simple como el del laboratorio 1, pero su espera solo la detiene a ella: FreeRTOS ejecuta las demás mientras tanto.

Se probaron dos funciones de espera:

- **`vTaskDelay`** espera desde el momento en que se llama. Si la tarea llegó tarde, conserva ese retraso.
- **`vTaskDelayUntil`** espera hasta la siguiente hora ideal. Si la tarea llegó tarde, la espera es más corta y se recupera.

## Gráficas de tiempo ideal

Muestran cuándo debería trabajar cada elemento si el código y los mensajes no tardaran nada.

![Laboratorio 1: rojo, verde, azul, servo 1 y servo 2 trabajan uno tras otro en un ciclo de 42.86 s](docs/img/tiempo_ideal_lab1.png)

En el laboratorio 1 nunca trabajan dos elementos a la vez. En los demás, cada uno sigue su propio ritmo:

![Laboratorios 2, 3 y 4: los cinco elementos trabajan al mismo tiempo, cada uno con su periodo](docs/img/tiempo_ideal_labs2a4.png)

El barrido dura 5.43 s en el laboratorio 1 y 5.40 s en los demás porque el primero repite las posiciones 0° y 180°.

## Comparación

Mediciones en la placa durante unos 74 segundos (el laboratorio 1, durante unos 4 minutos). El *drift* es la diferencia entre el tiempo real y el ideal.

| | Lab 1 | Lab 2 | Lab 3 | Lab 4 `vTaskDelay` | Lab 4 `vTaskDelayUntil` |
|---|---|---|---|---|---|
| **Técnica** | Esperas en secuencia | Un delay y un contador | Revisar el reloj | Tareas | Tareas |
| **¿Simultáneo?** | No | Sí | Sí | Sí | Sí |
| **Rojo enciende cada** | 42860 ms | 2000 a 2012 ms | 2000 ms | 2000 ms | 1999 a 2001 ms |
| **Barrido cada** | 42860 ms | 5404 a 5416 ms | 5400 ms | 5400 ms | 5399 a 5401 ms |
| **Drift** | No aplica | 148 ms y creciendo | 0 ms | 5 a 36 ms, constante | 0 a 1 ms |
| **Procesador** | Libre en las esperas | Libre en las esperas | Siempre ocupado | Libre en las esperas | Libre en las esperas |

Los periodos no incluyen el primero de cada elemento, porque al arrancar varios imprimen a la vez y se retrasan. El uso del procesador se deduce del código; no se midió.

### Conclusiones

1. **Lab 1 -> Lab 2:** se gana simultaneidad. El rojo pasa de encender cada 42.86 s a cada 2 s, pero el tiempo se va atrasando.
2. **Lab 2 -> Lab 3:** se gana precisión. El retraso deja de acumularse, a cambio de ocupar el procesador todo el tiempo.
3. **Lab 3 -> Lab 4:** con `vTaskDelayUntil` se conserva la precisión y se libera el procesador. Además, cada elemento se programa por separado. El costo es más memoria: cada tarea reserva 4 KB.
4. **`vTaskDelay` o `vTaskDelayUntil`:** para acciones periódicas conviene `vTaskDelayUntil`. Con `vTaskDelay`, el retraso del arranque nunca se recuperó.

La idea común del laboratorio 3 y de `vTaskDelayUntil` es calcular cada acción a partir de la **hora ideal** de la anterior y no de la real.

## Arquitectura del programa

### Capas

Cada capa usa solo las de abajo, nunca las de arriba. Los laboratorios deciden **cuándo** actuar y el componente `bsp` sabe **cómo** controlar el hardware:

| Capa | Dónde | Qué contiene |
|---|---|---|
| Aplicación | `main/` | `app_main`, un archivo por laboratorio y el menú para elegirlo (`Kconfig.projbuild`) |
| BSP | `components/bsp/` | Todo lo específico de la placa: pines, PWM del LED y PWM de los servos |
| ESP-IDF | Framework | Drivers del ESP32, FreeRTOS, temporizador y mensajes |

### Dependencias

Cada flecha significa "usa a". La línea punteada (`PRIV_REQUIRES`) indica que la dependencia es interna: los headers públicos no la exponen.

```mermaid
flowchart TD
    subgraph APP["Aplicación (main)"]
        main_c["main.c"]
        lab_h["lab.h<br/>lab_run"]
        lab1["lab1_sequential.c"]
        lab2["lab2_tick.c"]
        lab3["lab3_millis.c"]
        lab4["lab4_freertos.c"]
    end

    subgraph BOARD["BSP"]
        bsp["bsp"]
    end

    subgraph IDF["ESP-IDF"]
        timing["FreeRTOS / esp_timer / log"]
        drivers["esp_driver_gpio / ledc / mcpwm"]
    end

    main_c --> lab_h
    lab1 --> lab_h
    lab2 --> lab_h
    lab3 --> lab_h
    lab4 --> lab_h

    APP -.-> bsp
    APP -.-> timing
    bsp -.-> drivers
```

Todos los laboratorios implementan la misma función, `lab_run()`, y solo se compila el archivo del elegido. Por eso `main.c` nunca cambia y los cuatro usan los mismos drivers.

`lab_self_test.c`, que no aparece en el diagrama, funciona igual: es la prueba de conexiones.

### Dentro del BSP

`bsp.h` es la única entrada para inicializar la placa. `bsp_config.h` es privado, así que los laboratorios no conocen los pines.

```mermaid
flowchart TD
    bsp_c["bsp.c"] --> bsp_h["bsp.h"]
    bsp_c --> rgb_h["bsp_rgb_led.h"]
    bsp_c --> servo_h["bsp_servo.h"]

    rgb_c["bsp_rgb_led.c"] --> rgb_h
    servo_c["bsp_servo.c"] --> servo_h

    rgb_c --> config["bsp_config.h (privado)"]
    servo_c --> config

    rgb_c --> ledc["driver/ledc"]
    servo_c --> mcpwm["driver/mcpwm_prelude"]
```

### El programa en ejecución

En los laboratorios 1, 2 y 3 una sola tarea controla los cinco elementos:

```mermaid
flowchart LR
    loop["Tarea principal<br/>superloop"] -- "LEDC, 5 kHz" --> leds(["LED RGB"])
    loop -- "MCPWM, 50 Hz" --> servos(["2 servos"])
    loop -- "mensajes" --> serial(["Monitor serie"])
```

En el laboratorio 4, la tarea principal crea cinco tareas y termina:

```mermaid
flowchart LR
    main_task["Tarea principal<br/>crea las tareas y termina"] --> led_red["led_red<br/>cada 1 s"]
    main_task --> led_green["led_green<br/>cada 5 s"]
    main_task --> led_blue["led_blue<br/>cada 10 s"]
    main_task --> servo_1["servo_1<br/>cada 15 ms"]
    main_task --> servo_2["servo_2<br/>cada 15 ms"]

    led_red --> leds(["LED RGB"])
    led_green --> leds
    led_blue --> leds
    servo_1 --> servos(["2 servos"])
    servo_2 --> servos
```

Las cinco tareas tienen la misma prioridad y también escriben en el monitor serie. No intercambian datos entre ellas: cada una controla su propia salida.

**¿Por qué los servos usan MCPWM y no LEDC, como el LED?** En el ESP32, LEDC puede detener el programa hasta que termina el periodo anterior, que en un servo dura 20 ms. Eso alteraba los tiempos que se querían medir. MCPWM aplica el nuevo ángulo en el siguiente periodo sin detener el programa.

## Conexiones

| Señal | GPIO |
|---|---|
| LED rojo | 13 |
| LED verde | 14 |
| LED azul | 12 |
| Servo 1 | 18 |
| Servo 2 | 19 |

- El LED RGB es de **cátodo común**, con una resistencia por color.
- Los servos (SG90) se alimentan con **5 V** y comparten tierra (GND) con el ESP32.
- Los pines se cambian en [`components/bsp/src/bsp_config.h`](components/bsp/src/bsp_config.h).
