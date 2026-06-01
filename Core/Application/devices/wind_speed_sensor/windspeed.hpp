#ifndef WIND_SPEED_SENSOR_HPP_
#define WIND_SPEED_SENSOR_HPP_

#include "../Application/libraries/Modbus/modbus.hpp"

#define SENSOR_ADDR 0x03

class WindSpeed
{
public:
  WindSpeed(Modbus* mb, uint8_t addr = SENSOR_ADDR);

  float getWindSpeed();

private:
  void readWindSpeed(float& windSpeed);

  Modbus *modbus;
  uint8_t slaveAddr;
};

#endif /* WIND_SPEED_SENSOR_HPP_ */
