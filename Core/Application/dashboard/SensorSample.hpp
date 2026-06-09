#ifndef APP_DASHBOARD_SENSOR_SAMPLE_HPP_
#define APP_DASHBOARD_SENSOR_SAMPLE_HPP_

#include <stdint.h>

/**
 * @file SensorSample.hpp
 * @brief Tipo de mensagem que trafega na fila (Queue) do FreeRTOS.
 *
 * Esta é a "moeda de troca" entre as tasks produtoras (sensores) e a
 * task consumidora (dashboard). Como a struct é POD (Plain Old Data) e
 * é COPIADA por valor para dentro da fila, cada amostra fica isolada:
 * o produtor pode reaproveitar sua variável local imediatamente após o
 * xQueueSend, sem risco de o consumidor ler "lixo" pela metade.
 */

/** Identifica qual sensor gerou a amostra. */
enum class SensorId : uint8_t
{
    Rainfall  = 0,   ///< Sensor de chuva (mm), via I2C.
    WindSpeed = 1,   ///< Sensor de velocidade do vento (m/s), via Modbus.

    Count            ///< Sempre por último: quantidade de sensores.
};

/**
 * @brief Uma amostra de sensor.
 *
 * É deliberadamente pequena e trivialmente copiável para que a fila do
 * FreeRTOS a transporte por valor de forma barata e atômica.
 */
struct SensorSample
{
    SensorId  id;     ///< Origem da amostra.
    float     value;  ///< Valor já convertido (mm ou m/s).
    uint32_t  tick;   ///< xTaskGetTickCount() no instante da leitura.
};

#endif /* APP_DASHBOARD_SENSOR_SAMPLE_HPP_ */
