#ifndef MH_H
#define MH_H

#include "stm32f7xx_hal.h"
#include "cmsis_os.h"

#define MH_DIGITAL_PIN   GPIO_PIN_7
#define MH_DIGITAL_PORT  GPIOG

extern volatile uint8_t mh_line;
extern osThreadId mhSensorTaskHandle;

void    MH_Init(void);
uint8_t MH_Read(void);
void    MH_Task(void const *argument);

#endif
