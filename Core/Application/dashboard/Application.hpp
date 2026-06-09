#ifndef APP_DASHBOARD_APPLICATION_HPP_
#define APP_DASHBOARD_APPLICATION_HPP_

#include "main.h"   /* I2C_HandleTypeDef, UART_HandleTypeDef, GPIO_TypeDef */

/**
 * @file Application.hpp
 * @brief Orquestrador: cria a fila compartilhada e as 3 tasks.
 *
 *   [RainfallTask]  --\
 *                       >--->  [ Queue<SensorSample> ]  --->  [DashboardTask]
 *   [WindSpeedTask] --/                                          (LVGL view)
 *
 * Dois produtores, um consumidor. A fila do FreeRTOS serializa as
 * escritas (sem mutex) e desacopla a cadência de leitura dos sensores da
 * cadência de desenho da tela.
 *
 * Chamável a partir de C (main.c) por ser extern "C".
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Inicializa a aplicação e dá start nas tasks.
 *
 * Deve ser chamada DEPOIS do scheduler iniciar e do LVGL estar
 * inicializado (ex.: dentro de StartDefaultTask), pois cria objetos LVGL.
 *
 * @param hi2c          Handle I2C do sensor de chuva (ex.: &hi2c1).
 * @param huart         Handle UART do barramento Modbus (ex.: &huart6).
 * @param modbusDePort  Porta GPIO do pino DE/RE do transceiver RS-485.
 * @param modbusDePin   Pino GPIO do DE/RE.
 */
void Application_Start(I2C_HandleTypeDef* hi2c,
                       UART_HandleTypeDef* huart,
                       GPIO_TypeDef* modbusDePort,
                       uint16_t modbusDePin);

#ifdef __cplusplus
}
#endif

#endif /* APP_DASHBOARD_APPLICATION_HPP_ */
