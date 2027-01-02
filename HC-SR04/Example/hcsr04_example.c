/* Пример: опрос HC-SR04 раз в 100 мс, с температурной компенсацией от
   датчика DS18B20 (см. ds18b20.h), если он у вас уже используется.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "hcsr04.h"

extern TIM_HandleTypeDef htim2; /* свободный таймер, 1 мкс на тик */

/* USER CODE BEGIN PV */
static Hcsr04 sensor;

float distanceCm;             /* последнее измерение, °C не требуется */
Hcsr04Status distanceStatus;  /* для отладки */
float airTemperatureC = 20.0f; /* если нет датчика температуры - просто
                                   разумное значение по умолчанию */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_TIM2_Init() */
void hcsr04Setup(void)
{
    HAL_TIM_Base_Start(&htim2); /* таймер должен уже считать */

    hcsr04Init(&sensor, &htim2, TRIG_GPIO_Port, TRIG_Pin,
                                ECHO_GPIO_Port, ECHO_Pin);
}

/* Вызывать в цикле while (1), не чаще раза в 60 мс */
void hcsr04Poll(void)
{
    /* если есть датчик температуры рядом - используйте свежее значение
       с него вместо airTemperatureC; формула не требует компенсации,
       если достаточно точности попроще - используйте hcsr04Read() */
    distanceStatus = hcsr04ReadWithTemperature(&sensor, airTemperatureC,
                                               &distanceCm);

    if (distanceStatus == HCSR04_OK) {
        /* distanceCm - свежее измерение */
    }

    HAL_Delay(100);
}
