#include "task_sensors.h"
#include "ultrasonic_sensor/ultrasonic.h"
#include "mh_sensor/mh.h"

#define TASK_PERIOD_MS 50U

volatile float   ts_dist_cm = -1.0f;
volatile uint8_t ts_mh_line = 0U;
osThreadId taskSensorsHandle;

void TaskSensors_Init(TIM_HandleTypeDef *htim)
{
    Ultrasonic_Init(htim);
    MH_Init();
}

void TaskSensors_Run(void const *argument)
{
    (void)argument;
    for (;;)
    {
        ts_dist_cm = Ultrasonic_Read_cm();
        ts_mh_line = MH_Read();
        osDelay(TASK_PERIOD_MS);
    }
}
