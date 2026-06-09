# Dashboard concorrente com Queue do FreeRTOS

Estudo de caso: dois sensores lidos por **tasks independentes**, ambos
publicando na **mesma fila** do FreeRTOS, e um **dashboard LVGL** atualizado
em tempo real por uma única task consumidora.

## Arquitetura (produtor/consumidor)

```
  [RainfallTask]  --(xQueueSend)--\
                                    >---> [ Queue<SensorSample> ] ---(xQueueReceive)---> [DashboardTask] -> LVGL
  [WindSpeedTask] --(xQueueSend)--/
        (1 task por sensor)              (buffer thread-safe)            (consumidor único = dono da UI)
```

- `SensorSample.hpp` — a mensagem (`id`, `value`, `tick`) que trafega na fila.
- `SensorTasks.{hpp,cpp}` — as duas tasks **produtoras** (uma por sensor).
- `Dashboard.{hpp,cpp}` — a **view** LVGL (com fallback de log).
- `Application.{hpp,cpp}` — cria a fila + as 3 tasks; expõe `Application_Start()`.

## Como a concorrência é tratada

1. **Escrita concorrente na fila** — a fila do FreeRTOS é internamente
   protegida por seções críticas. Por isso os dois produtores podem chamar
   `xQueueSend()` "ao mesmo tempo" sem corromper dados e **sem mutex extra**.
2. **Dados isolados** — `SensorSample` é copiado *por valor* para dentro da
   fila; cada amostra fica completa e independente.
3. **UI sem corrida** — o LVGL **não** é thread-safe, então apenas a
   `DashboardTask` cria e atualiza widgets (dono único). Nenhuma outra task
   toca em objetos LVGL.
4. **Barramentos** — Rainfall usa I2C e WindSpeed usa Modbus/UART
   (barramentos distintos), então não há contenção de hardware entre elas.
   *Se compartilhassem o mesmo barramento*, bastaria proteger o acesso ao
   barramento com um mutex (a fila continuaria sem mutex).

## Integração

Em `main.c`, dentro de `StartDefaultTask` (bloco `USER CODE BEGIN 5`):

```c
lvgl_port_init();   /* display LTDC/DMA2D + touch FT5336 (ver libraries/lvgl_port) */
Application_Start(&hi2c1, &huart6, GPIOG, GPIO_PIN_9);
```

Ajuste o handle de UART e o pino DE/RE do RS-485 conforme seu hardware.

## Checklist de build (STM32CubeIDE)

- Adicione `Core/Application/dashboard` às **source folders** e aos
  **include paths** do projeto (C++).
- A pasta do LVGL já deve estar no include path (o porte usa `lvgl.h`).
- Para rodar o consumidor sem a tela ligada, compile com
  `APP_DASHBOARD_USE_LVGL=0` e implemente `Dashboard_LogHook()`.
- Se `xQueueCreate`/`xTaskCreate` falharem, aumente `configTOTAL_HEAP_SIZE`
  no `FreeRTOSConfig.h` (hoje em 32 KB).
```
