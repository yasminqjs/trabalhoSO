#include "rainfall.hpp"

/** @brief Construtor da classe Rainfall.
 * @param i2c Ponteiro para a estrutura de configuração do I2C utilizada para comunicação com o sensor de chuva.
 */

Rainfall::Rainfall(I2C_HandleTypeDef* i2c)
{
    m_i2c = i2c;
}

/** @brief Inicializa o sensor de chuva.
 * Esta função verifica se o sensor está respondendo corretamente e realiza as configurações iniciais necessárias.
 */

void Rainfall::init(void)
{
    HAL_I2C_IsDeviceReady(m_i2c, SENSOR_ADDR, 3, 100);
}

/** @brief Obtém a quantidade de chuva acumulada em milímetros.
 * Esta função lê os dados do sensor e converte o valor bruto para milímetros de chuva acumulada.
 */

float Rainfall::getRainfall()
{
    float rainfall = 0.0f;
    readRainfall(rainfall);
    return rainfall;
}

/** @brief Lê os dados do sensor de chuva e converte para milímetros.
 * Esta função realiza a comunicação I2C para ler os dados brutos do sensor e converte o valor para milímetros de chuva acumulada.
 */

void Rainfall::readRainfall(float &rainfall)
{
    uint8_t reg = 0x10;
    uint8_t buff[4];
    uint32_t raw;

    // Escreve o endereço do registro que deseja ler
    HAL_I2C_Master_Transmit(m_i2c, SENSOR_ADDR, &reg, 1, 100);

    // Lê 4 bytes de dados do sensor
    HAL_I2C_Master_Receive(m_i2c, SENSOR_ADDR, buff, 4, 100);

    // Converte os 4 bytes lidos em um valor bruto de 32 bits
    raw =
          ((uint32_t)buff[0])
        | ((uint32_t)buff[1] << 8)
        | ((uint32_t)buff[2] << 16)
        | ((uint32_t)buff[3] << 24);

    // Converte o valor bruto para milímetros de chuva acumulada
    rainfall = raw / 10000.0f;
}
