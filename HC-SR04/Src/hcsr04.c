#include "hcsr04.h"

/* Сколько ждать начала эха после импульса запуска - эхо должно
   появиться почти сразу (доли мс); если дольше - модуль не отвечает */
#define HCSR04_START_TIMEOUT_US 10000U

/* Сколько ждать окончания эха - с запасом больше собственного
   внутреннего таймаута датчика на отсутствие препятствия (~38 мс) */
#define HCSR04_ECHO_TIMEOUT_US 60000U

#define TIMEOUT_MARK 0xFFFFFFFFU

static void delayUs(Hcsr04 *sensor, uint16_t us)
{
    __HAL_TIM_SET_COUNTER(sensor->timer, 0);
    while (__HAL_TIM_GET_COUNTER(sensor->timer) < us) {
        /* ждём */
    }
}

/* Выдать импульс запуска и измерить длительность высокого уровня Echo
   (в мкс). TIMEOUT_MARK - эхо не началось или не закончилось вовремя. */
static uint32_t measurePulseUs(Hcsr04 *sensor)
{
    HAL_GPIO_WritePin(sensor->trigPort, sensor->trigPin, GPIO_PIN_RESET);
    delayUs(sensor, 2U); /* гарантированно низкий уровень перед импульсом */
    HAL_GPIO_WritePin(sensor->trigPort, sensor->trigPin, GPIO_PIN_SET);
    delayUs(sensor, 10U); /* импульс запуска - не меньше 10 мкс */
    HAL_GPIO_WritePin(sensor->trigPort, sensor->trigPin, GPIO_PIN_RESET);

    __HAL_TIM_SET_COUNTER(sensor->timer, 0);
    while (HAL_GPIO_ReadPin(sensor->echoPort, sensor->echoPin) == GPIO_PIN_RESET) {
        if (__HAL_TIM_GET_COUNTER(sensor->timer) > HCSR04_START_TIMEOUT_US) {
            return TIMEOUT_MARK; /* модуль вообще не отвечает */
        }
    }

    __HAL_TIM_SET_COUNTER(sensor->timer, 0);
    while (HAL_GPIO_ReadPin(sensor->echoPort, sensor->echoPin) == GPIO_PIN_SET) {
        if (__HAL_TIM_GET_COUNTER(sensor->timer) > HCSR04_ECHO_TIMEOUT_US) {
            return TIMEOUT_MARK; /* препятствия нет в пределах дальности */
        }
    }

    return __HAL_TIM_GET_COUNTER(sensor->timer);
}

void hcsr04Init(Hcsr04 *sensor, TIM_HandleTypeDef *timer,
               GPIO_TypeDef *trigPort, uint16_t trigPin,
               GPIO_TypeDef *echoPort, uint16_t echoPin)
{
    sensor->timer = timer;
    sensor->trigPort = trigPort;
    sensor->trigPin = trigPin;
    sensor->echoPort = echoPort;
    sensor->echoPin = echoPin;

    HAL_GPIO_WritePin(trigPort, trigPin, GPIO_PIN_RESET);
}

Hcsr04Status hcsr04Read(Hcsr04 *sensor, float *distanceCm)
{
    uint32_t pulseUs = measurePulseUs(sensor);

    if (pulseUs == TIMEOUT_MARK) {
        return HCSR04_TIMEOUT;
    }

    /* 340 м/с (воздух, ~15-20°C): расстояние = время*скорость/2 */
    *distanceCm = (float)pulseUs / 58.0f;

    return HCSR04_OK;
}

Hcsr04Status hcsr04ReadWithTemperature(Hcsr04 *sensor, float temperatureC,
                                      float *distanceCm)
{
    uint32_t pulseUs = measurePulseUs(sensor);

    if (pulseUs == TIMEOUT_MARK) {
        return HCSR04_TIMEOUT;
    }

    /* скорость звука в воздухе, м/с, линейное приближение от температуры */
    float speedOfSound = 331.3f + 0.606f * temperatureC;

    /* расстояние[см] = время[мкс] * скорость[м/с] / 20000 */
    *distanceCm = (float)pulseUs * speedOfSound / 20000.0f;

    return HCSR04_OK;
}
