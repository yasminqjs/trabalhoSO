#ifndef MODBUS_HPP
#define MODBUS_HPP

#include "main.h"
#include <stdint.h>

class Modbus
{
public:

    Modbus(
        UART_HandleTypeDef* huart,
        GPIO_TypeDef* port,
        uint16_t pin
    );

    HAL_StatusTypeDef ReadHoldingRegisters(
        uint8_t slaveAddr,
        uint16_t regAddr,
        uint16_t quantity,
        uint8_t* response
    );

private:
    UART_HandleTypeDef* m_uart;

    GPIO_TypeDef* dePort;
    uint16_t dePin;

    uint16_t CRC16(uint8_t* buf, int len);

    void TX_Mode(void);
    void RX_Mode(void);

};

#endif
