#include "windspeed.hpp"

/** @brief Construtor da classe windSpeed.
 * @param mb Ponteiro para a instância do Modbus utilizada para comunicação com o sensor.
 * @param addr Endereço do sensor de velocidade do vento (padrão é 0x03).
 */

WindSpeed::WindSpeed(
    Modbus* mb,
    uint8_t addr
)
{
    modbus = mb;
    slaveAddr = addr;
}

/** @brief Obtém a velocidade do vento em metros por segundo.
 * Esta função lê os dados do sensor de velocidade do vento e converte o valor bruto para metros por segundo.
 */

float WindSpeed::getWindSpeed()
{
    float wind_speed = 0.0f;
    readWindSpeed(wind_speed);
    return wind_speed;
}

/** @brief Obtém a velocidade do vento em metros por segundo.
 * Esta função lê os dados do sensor de velocidade do vento e converte o valor bruto para metros por segundo.
 */

void WindSpeed::readWindSpeed(float &windSpeed)
{
    uint8_t rx[7];

    uint16_t rawValue;

    uint16_t crcRx;
    uint16_t crcCalc;

    if(modbus->ReadHoldingRegisters(
           slaveAddr,
           0x0000,
           0x0001,
           rx
       ) == HAL_OK)
    {
        crcRx = rx[5] | (rx[6] << 8);

        crcCalc = 0xFFFF;

        for(int pos = 0; pos < 5; pos++)
        {
            crcCalc ^= (uint16_t)rx[pos];

            for(int i = 0; i < 8; i++)
            {
                if(crcCalc & 0x0001)
                {
                    crcCalc >>= 1;
                    crcCalc ^= 0xA001;
                }
                else
                {
                    crcCalc >>= 1;
                }
            }
        }

        if(crcRx == crcCalc)
        {
            rawValue = (rx[3] << 8) | rx[4];

            windSpeed = rawValue / 10.0f;
        }
    }
}

