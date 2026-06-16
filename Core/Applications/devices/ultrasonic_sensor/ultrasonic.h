#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include "stm32f7xx_hal.h"
#include "cmsis_os.h"

#define HCSR04_TRIG_PIN         GPIO_PIN_0
#define HCSR04_TRIG_PORT        GPIOI
#define HCSR04_ECHO_PIN         GPIO_PIN_6
#define HCSR04_ECHO_PORT        GPIOH
#define SOUND_CM_PER_US         0.01715f
#define HCSR04_MAX_DISTANCE_CM  400.0f
#define HCSR04_TIMEOUT_US       25000UL

extern volatile float ultrasonic_dist_cm;
extern osThreadId ultrasonicTaskHandle;

void  Ultrasonic_Init(TIM_HandleTypeDef *htim);
float Ultrasonic_Read_cm(void);
void  Ultrasonic_Task(void const *argument);

#endif
