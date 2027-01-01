/* Пример: несколько датчиков DS18B20 на одной линии.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "ds18b20.h"

extern TIM_HandleTypeDef htim2; /* свободный таймер, 1 мкс на тик - см. ds18b20.h */

/* USER CODE BEGIN PV */
static Ds18b20Bus dsBus;

uint8_t dsSensors[8][8];  /* ROM-коды найденных датчиков */
uint8_t dsSensorCount;    /* сколько реально найдено */
float dsTemperatures[8];  /* последние показания, по индексу как в dsSensors */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_TIM2_Init() */
void dsSetup(void)
{
    HAL_TIM_Base_Start(&htim2); /* таймер должен уже считать */

    ds18b20Init(&dsBus, &htim2, DS_GPIO_Port, DS_Pin);

    dsSensorCount = ds18b20Search(&dsBus, dsSensors, 8);
}

/* Вызывать в цикле while (1), не чаще раза в секунду */
void dsPoll(void)
{
    if (dsSensorCount == 0U) {
        return; /* датчики не найдены при старте */
    }

    /* запускаем преобразование сразу у всех датчиков - они считают
       температуру параллельно, ждать нужно только один раз */
    ds18b20StartConvert(&dsBus, NULL);
    HAL_Delay(ds18b20ConversionTimeMs(12U));

    for (uint8_t i = 0; i < dsSensorCount; i++) {
        float temperature;
        if (ds18b20ReadTemperature(&dsBus, dsSensors[i], &temperature)
            == DS_OK) {
            dsTemperatures[i] = temperature;
        }
    }
}
