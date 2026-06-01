#ifndef BSP_HPP_
#define BSP_HPP_

#include "main.h"

class BSP final {
public:
  static constexpr size_t kHWTestsStackSize = 2048;

  //================================= Scaling ==================================//
  static inline uint32_t CommunicationTramsPeriod = 2000;
  static inline uint32_t SensorReadPeriod = 500;

  //================================= Display ==================================//

};

#endif /* BSP_H_ */
