#include "modbus.hpp"

/* * @brief Construtor da classe Modbus.
 * @param huart Ponteiro para a estrutura de configuração da UART utilizada para comunicação Modbus.
 * @param port Ponteiro para a estrutura do GPIO utilizada para controle do pino DE/RE.
 * @param pin Número do pino GPIO utilizado para controle do pino DE/RE.
 */

Modbus::Modbus(
    UART_HandleTypeDef* huart,
    GPIO_TypeDef* port,
    uint16_t pin
)
{
    m_uart = huart;

    dePort = port;
    dePin = pin;
}

/* * @brief Calcula o CRC16 para um buffer de dados.
 * @param buf Ponteiro para o buffer de dados.
 * @param len Comprimento do buffer de dados.
 * @return uint16_t O valor do CRC16 calculado.
 */

uint16_t Modbus::CRC16(uint8_t* buf, int len)
{
    uint16_t crc = 0xFFFF;

    for(int pos = 0; pos < len; pos++)
    {
        crc ^= (uint16_t)buf[pos];

        for(int i = 0; i < 8; i++)
        {
            if(crc & 0x0001)
            {
                crc >>= 1;
                crc ^= 0xA001;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return crc;
}

/** @brief Coloca o transceptor RS-485 em modo de transmissão.
 * Esta função ativa o pino DE/RE para permitir a transmissão de dados.
 */

void Modbus::TX_Mode(void)
{
    HAL_GPIO_WritePin(
        dePort,
        dePin,
        GPIO_PIN_SET
    );
}

/** @brief Coloca o transceptor RS-485 em modo de recepção.
 * Esta função desativa o pino DE/RE para permitir a recepção de dados.
 */

void Modbus::RX_Mode(void)
{
    HAL_GPIO_WritePin(
        dePort,
        dePin,
        GPIO_PIN_RESET
    );
}

/* * @brief Lê os registros de retenção de um dispositivo Modbus.
 * Esta função envia uma solicitação de leitura de registros de retenção para o dispositivo especificado e aguarda a resposta.
 * @param slaveAddr Endereço do dispositivo Modbus a ser lido.
 * @param regAddr Endereço do primeiro registro a ser lido.
 * @param quantity Quantidade de registros a serem lidos.
 * @param response Ponteiro para o buffer onde a resposta será armazenada. O buffer deve ser grande o suficiente para conter os dados dos registros lidos.
 * @return HAL_StatusTypeDef O status da operação de leitura. Retorna HAL_OK se a leitura foi bem-sucedida, ou um código de erro caso contrário.
 */

HAL_StatusTypeDef Modbus::ReadHoldingRegisters(
    uint8_t slaveAddr,
    uint16_t regAddr,
    uint16_t quantity,
    uint8_t* response
)
{
    uint8_t tx[8];

    uint16_t crc;

    tx[0] = slaveAddr;
    tx[1] = 0x03;

    tx[2] = (regAddr >> 8) & 0xFF;
    tx[3] = regAddr & 0xFF;

    tx[4] = (quantity >> 8) & 0xFF;
    tx[5] = quantity & 0xFF;

    crc = CRC16(tx, 6);

    tx[6] = crc & 0xFF;
    tx[7] = (crc >> 8) & 0xFF;

    TX_Mode();

    HAL_UART_Transmit(m_uart, tx, 8, 100);

    HAL_Delay(2);

    RX_Mode();

    return HAL_UART_Receive(
        m_uart,
        response,
        5 + (2 * quantity),
        200
    );
}
