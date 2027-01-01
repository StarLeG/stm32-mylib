/*
    Пример: двухступенчатое управление нагревателем через два реле
    (слабый и сильный нагрев), по показаниям датчика температуры.

    Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "hyst2.h"

/* USER CODE BEGIN PV */
static Hyst2 heaterHyst;

float temperature = 18.0f; /* сюда кладите реальное значение с датчика/АЦП */
uint8_t heaterStage;       /* 0 - выключено, 1 - слабый нагрев, 2 - сильный */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() */
void heaterControlSetup(void)
{
    /* нагрев: чем ниже температура, тем больше нужно греть.
       ступень 1: вкл при <= 19.5, выкл при >= 20.5
       ступень 2: вкл при <= 18.5, выкл при >= 19.5 (более глубокое отклонение) */
    hyst2Init(&heaterHyst, false, 19.5f, 20.5f, 18.5f, 19.5f);
}

/* Вызывать в цикле while (1), достаточно раз в секунду - это не ПИД,
   быстрый опрос не нужен */
void heaterControlUpdate(void)
{
    heaterStage = hyst2Update(&heaterHyst, temperature);

    HAL_GPIO_WritePin(HEATER1_GPIO_Port, HEATER1_Pin,
                      (heaterStage >= 1U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(HEATER2_GPIO_Port, HEATER2_Pin,
                      (heaterStage == 2U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
