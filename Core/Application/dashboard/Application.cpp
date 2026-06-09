#include "Application.hpp"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "BSP.hpp"
#include "SensorSample.hpp"
#include "SensorTasks.hpp"
#include "Dashboard.hpp"

#include "../libraries/Modbus/modbus.hpp"
#include "../devices/rainfall_sensor/rainfall.hpp"
#include "../devices/wind_speed_sensor/windspeed.hpp"

/**
 * @file Application.cpp
 * @brief Cria a fila + tasks e contém a task consumidora (dashboard).
 */

/* ----------------------------- Parâmetros ------------------------------ */

/** Quantas amostras a fila guarda antes de saturar. */
static constexpr UBaseType_t kQueueLength = 8;

/* O período de leitura vem de BSP::SensorReadPeriod, lido em tempo de
 * execução dentro de Application_Start (não é constexpr pois BSP usa
 * 'inline' mutável, permitindo ajuste em runtime). */

/** Tamanhos de stack (em palavras de 4 bytes). */
static constexpr uint16_t kProducerStackWords  = 256;   /* 1 KB  */
static constexpr uint16_t kDashboardStackWords = 1536;  /* 6 KB  */

/** Prioridades (configMAX_PRIORITIES = 7). */
static constexpr UBaseType_t kProducerPrio  = 2;
static constexpr UBaseType_t kDashboardPrio = 3;  /* consumidor ligeiramente acima */

/** Quanto a task consumidora espera por uma amostra antes de redesenhar. */
static constexpr uint32_t kConsumerWaitMs = 5;    /* mantém o LVGL fluido */

/* ----------------------- Estado estático (sem heap) -------------------- */

static QueueHandle_t      s_sensorQueue = nullptr;
static Dashboard          s_dashboard;

static RainfallTaskArgs   s_rainfallArgs;
static WindSpeedTaskArgs  s_windSpeedArgs;

/* ----------------------------- Consumidor ------------------------------ */

/**
 * @brief Task CONSUMIDORA: dona única da UI.
 *
 * Bloqueia esperando amostras na fila; a cada amostra recebida atualiza o
 * widget correspondente; a cada iteração chama tick() para o LVGL desenhar.
 * Por ser a única task que toca em objetos LVGL, não há concorrência na UI.
 */
static void DashboardTask(void* /*pvParameters*/)
{
    s_dashboard.init();

    const TickType_t wait = pdMS_TO_TICKS(kConsumerWaitMs);

    for (;;)
    {
        SensorSample sample;

        /* Espera curta: se chegar amostra, atualiza; senão, segue e redesenha. */
        if (xQueueReceive(s_sensorQueue, &sample, wait) == pdTRUE)
        {
            s_dashboard.update(sample);
        }

        s_dashboard.tick();
    }
}

/* ------------------------------ Bootstrap ------------------------------ */

extern "C" void Application_Start(I2C_HandleTypeDef* hi2c,
                                  UART_HandleTypeDef* huart,
                                  GPIO_TypeDef* modbusDePort,
                                  uint16_t modbusDePin)
{
    /* Objetos com tempo de vida = aplicação inteira (static local = 1x). */
    static Rainfall   rainfall(hi2c);
    static Modbus     modbus(huart, modbusDePort, modbusDePin);
    static WindSpeed  windSpeed(&modbus);

    /* 1) Fila compartilhada: itens copiados por valor. */
    s_sensorQueue = xQueueCreate(kQueueLength, sizeof(SensorSample));
    if (s_sensorQueue == nullptr)
    {
        return; /* sem heap suficiente: aborta o start da aplicação */
    }

    /* 2) Argumentos das tasks produtoras (período vindo do BSP). */
    const uint32_t periodMs = BSP::SensorReadPeriod; /* 500 ms por padrão */
    s_rainfallArgs  = { &rainfall,  s_sensorQueue, periodMs };
    s_windSpeedArgs = { &windSpeed, s_sensorQueue, periodMs };

    /* 3) Cria as tasks: 1 por sensor + 1 consumidor. */
    xTaskCreate(RainfallTask,  "Rainfall",  kProducerStackWords,
                &s_rainfallArgs,  kProducerPrio,  nullptr);

    xTaskCreate(WindSpeedTask, "WindSpeed", kProducerStackWords,
                &s_windSpeedArgs, kProducerPrio,  nullptr);

    xTaskCreate(DashboardTask, "Dashboard", kDashboardStackWords,
                nullptr,          kDashboardPrio, nullptr);
}
