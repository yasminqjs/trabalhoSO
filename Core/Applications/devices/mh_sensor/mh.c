#include "mh.h"

#define TASK_PERIOD_MS 50U

volatile uint8_t mh_line = 0U;
osThreadId mhSensorTaskHandle;

void MH_Init(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin  = MH_DIGITAL_PIN;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(MH_DIGITAL_PORT, &g);
}

uint8_t MH_Read(void)
{
    return (HAL_GPIO_ReadPin(MH_DIGITAL_PORT, MH_DIGITAL_PIN) == GPIO_PIN_RESET)
           ? 1U : 0U;
}

void MH_Task(void const *argument)
{
    (void)argument;
    for (;;)
    {
        mh_line = MH_Read();
        osDelay(TASK_PERIOD_MS);
    }
}
