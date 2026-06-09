#ifndef RAINFALL_SENSOR_HPP
#define RAINFALL_SENSOR_HPP

#include "main.h"

// 'static const' evita erro de múltipla definição quando este header é
// incluído em mais de um .cpp (cada unidade de compilação tem sua cópia).
static const uint8_t SENSOR_ADDR = (0x1d << 1);

class Rainfall
{
public:
  Rainfall(I2C_HandleTypeDef *hi2c);

  void init();
  float getRainfall();

private:
  void readRainfall(float &rainfall);

  I2C_HandleTypeDef *m_i2c;
  uint8_t slaveAddr;
};

#endif /* RAINFALL_SENSOR_HPP */
