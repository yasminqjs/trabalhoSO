#include "ultrasonic.h"

#define TASK_PERIOD_MS  50U
#define FILTER_SIZE     10U

static TIM_HandleTypeDef *_htim  = NULL;
static osMutexId          _mutex;
static float              _buf[FILTER_SIZE];
static uint8_t            _idx   = 0;
static uint8_t            _count = 0;

volatile float ultrasonic_dist_cm = -1.0f;
osThreadId     ultrasonicTaskHandle;

static void delay_us(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(_htim, 0);
    while (__HAL_TIM_GET_COUNTER(_htim) < us);
}

static float filter_add(float val)
{
    if (val < 0.0f) return ultrasonic_dist_cm;
    _buf[_idx] = val;
    _idx = (_idx + 1U) % FILTER_SIZE;
    if (_count < FILTER_SIZE) _count++;
    float sum = 0.0f;
    for (uint8_t i = 0; i < _count; i++) sum += _buf[i];
    return sum / (float)_count;
}

void Ultrasonic_Init(TIM_HandleTypeDef *htim)
{
    _htim = htim;

    HAL_TIM_Base_Stop(_htim);
    _htim->Init.Prescaler         = (108U - 1U);
    _htim->Init.Period            = 0xFFFF;
    _htim->Init.CounterMode       = TIM_COUNTERMODE_UP;
    _htim->Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    _htim->Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(_htim) != HAL_OK) { while(1); }
    HAL_TIM_Base_Start(_htim);

    GPIO_InitTypeDef g = {0};
    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_RESET);
    g.Pin   = HCSR04_TRIG_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HCSR04_TRIG_PORT, &g);

    g.Pin  = HCSR04_ECHO_PIN;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(HCSR04_ECHO_PORT, &g);

    osMutexDef(UltrasonicMutex);
    _mutex = osMutexCreate(osMutex(UltrasonicMutex));
}

float Ultrasonic_Read_cm(void)
{
    uint32_t t_start, t_end, elapsed;

    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_RESET);
    delay_us(2U);
    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_SET);
    delay_us(10U);
    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_RESET);

    __HAL_TIM_SET_COUNTER(_htim, 0U);
    while (HAL_GPIO_ReadPin(HCSR04_ECHO_PORT, HCSR04_ECHO_PIN) == GPIO_PIN_RESET)
    {
        if (__HAL_TIM_GET_COUNTER(_htim) > HCSR04_TIMEOUT_US)
            return -1.0f;
    }
    t_start = __HAL_TIM_GET_COUNTER(_htim);

    while (HAL_GPIO_ReadPin(HCSR04_ECHO_PORT, HCSR04_ECHO_PIN) == GPIO_PIN_SET)
    {
        if (__HAL_TIM_GET_COUNTER(_htim) > HCSR04_TIMEOUT_US)
            return -1.0f;
    }
    t_end = __HAL_TIM_GET_COUNTER(_htim);

    elapsed = (t_end >= t_start) ? (t_end - t_start)
                                 : ((0xFFFFU - t_start) + t_end);

    float dist = (float)elapsed * SOUND_CM_PER_US;
    return (dist > HCSR04_MAX_DISTANCE_CM) ? -1.0f : dist;
}

void Ultrasonic_Task(void const *argument)
{
    (void)argument;
    for (;;)
    {
        osMutexWait(_mutex, osWaitForever);
        float raw = Ultrasonic_Read_cm();
        ultrasonic_dist_cm = filter_add(raw);
        osMutexRelease(_mutex);
        osDelay(TASK_PERIOD_MS);
    }
}
