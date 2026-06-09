#include "SensorTasks.hpp"

#include "FreeRTOS.h"
#include "task.h"

/**
 * @file SensorTasks.cpp
 * @brief Implementação das tasks produtoras.
 *
 * Padrão de cada produtor:
 *   1. Lê o sensor (operação bloqueante de barramento, isolada nesta task).
 *   2. Monta um SensorSample com id, valor e timestamp.
 *   3. xQueueSend() para a fila compartilhada -> a struct é COPIADA.
 *   4. vTaskDelay() para manter o período de leitura.
 *
 * Nota: usamos vTaskDelay porque INCLUDE_vTaskDelayUntil está em 0 no
 * FreeRTOSConfig.h. Se quiser período rigorosamente fixo (sem drift),
 * habilite INCLUDE_vTaskDelayUntil e troque por vTaskDelayUntil().
 *
 * Observação de concorrência: cada task usa um barramento físico diferente
 * (I2C x Modbus/UART), portanto não há contenção de hardware entre elas.
 * Se compartilhassem o mesmo barramento, bastaria proteger o acesso ao
 * barramento (e não a fila) com um mutex do FreeRTOS.
 */

void RainfallTask(void* pvParameters)
{
    RainfallTaskArgs* args = static_cast<RainfallTaskArgs*>(pvParameters);

    args->sensor->init();

    const TickType_t period = pdMS_TO_TICKS(args->periodMs);

    for (;;)
    {
        SensorSample sample;
        sample.id    = SensorId::Rainfall;
        sample.value = args->sensor->getRainfall();
        sample.tick  = xTaskGetTickCount();

        // Timeout pequeno: se a fila estiver cheia, descartamos a amostra
        // mais antiga deste produtor em vez de bloquear o ciclo de leitura.
        // (Para nunca perder dados, troque por portMAX_DELAY.)
        xQueueSend(args->queue, &sample, pdMS_TO_TICKS(10));

        vTaskDelay(period);
    }
}

void WindSpeedTask(void* pvParameters)
{
    WindSpeedTaskArgs* args = static_cast<WindSpeedTaskArgs*>(pvParameters);

    const TickType_t period = pdMS_TO_TICKS(args->periodMs);

    for (;;)
    {
        SensorSample sample;
        sample.id    = SensorId::WindSpeed;
        sample.value = args->sensor->getWindSpeed();
        sample.tick  = xTaskGetTickCount();

        xQueueSend(args->queue, &sample, pdMS_TO_TICKS(10));

        vTaskDelay(period);
    }
}
