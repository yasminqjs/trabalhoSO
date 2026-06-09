#ifndef APP_DASHBOARD_SENSOR_TASKS_HPP_
#define APP_DASHBOARD_SENSOR_TASKS_HPP_

#include "FreeRTOS.h"
#include "queue.h"

#include "SensorSample.hpp"
#include "../devices/rainfall_sensor/rainfall.hpp"
#include "../devices/wind_speed_sensor/windspeed.hpp"

/**
 * @file SensorTasks.hpp
 * @brief Tasks PRODUTORAS: uma por sensor.
 *
 * Cada task é dona exclusiva do seu objeto de sensor e do seu barramento
 * (Rainfall -> I2C, WindSpeed -> Modbus/UART). Ambas escrevem na MESMA
 * fila. A fila do FreeRTOS já é internamente protegida por seções
 * críticas, então dois produtores podem chamar xQueueSend() ao mesmo
 * tempo sem corromper dados nem precisar de mutex adicional.
 */

/**
 * @brief Argumento passado a cada task produtora via pvParameters.
 *
 * Mantém ponteiro para o sensor, a fila de destino e o período de leitura.
 * Vive durante toda a aplicação (alocado pelo orquestrador).
 */
struct RainfallTaskArgs
{
    Rainfall*     sensor;
    QueueHandle_t queue;
    uint32_t      periodMs;
};

struct WindSpeedTaskArgs
{
    WindSpeed*    sensor;
    QueueHandle_t queue;
    uint32_t      periodMs;
};

/** Entry point da task do sensor de chuva. */
void RainfallTask(void* pvParameters);

/** Entry point da task do sensor de vento. */
void WindSpeedTask(void* pvParameters);

#endif /* APP_DASHBOARD_SENSOR_TASKS_HPP_ */
