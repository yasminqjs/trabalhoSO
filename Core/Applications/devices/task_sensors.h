#ifndef TASK_SENSORS_H
#define TASK_SENSORS_H

#include "stm32f7xx_hal.h"
#include "cmsis_os.h"

extern osThreadId taskSensorsHandle;

extern volatile float   ts_dist_cm;
extern volatile uint8_t ts_mh_line;

void TaskSensors_Init(TIM_HandleTypeDef *htim);
void TaskSensors_Run(void const *argument);

#endif
