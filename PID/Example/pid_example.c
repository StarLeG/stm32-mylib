/*
    Пример: регулирование скорости (по импульсам энкодера) через ШИМ на
    таймере, с ПИД-регулятором. Измерение берётся из encButtonGetSteps()
    (см. библиотеку encbutton) - импульсы за период вызова = скорость.

    Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "pid.h"
#include "encbutton.h"

extern TIM_HandleTypeDef htim3; /* таймер с каналом ШИМ на привод/нагреватель */

/* USER CODE BEGIN PV */
static Pid speedPid;
extern EncButton encoder; /* датчик скорости - используем как тахометр */

float speedSetpoint = 20.0f; /* желаемая скорость, импульсов за период регулирования */
float speedMeasured;         /* текущая скорость, для отладки */
float pidOutput;             /* выход регулятора, 0..100 (скважность ШИМ, %) */
/* USER CODE END PV */

#define PID_PERIOD_S 0.05f /* регулятор считается раз в 50 мс */

/* Вызвать после MX_TIM3_Init() и HAL_TIM_PWM_Start() */
void speedPidSetup(void)
{
    /* границы выхода - 0..100% скважности ШИМ; они же предел интегратора */
    pidInit(&speedPid, 3.0f, 2.0f, 0.05f, 0.0f, 100.0f);
}

/*
    Вызывать раз в PID_PERIOD_S (50 мс), например по таймерному прерыванию
    или по счётчику миллисекунд в цикле while (1).
*/
void speedPidUpdate(void)
{
    speedMeasured = (float)encButtonGetSteps(&encoder); /* импульсы за период */

    pidOutput = pidCompute(&speedPid, speedSetpoint, speedMeasured, PID_PERIOD_S);

    uint32_t arr = __HAL_TIM_GET_AUTORELOAD(&htim3);
    uint32_t pulse = (uint32_t)(pidOutput / 100.0f * (float)arr);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, pulse);
}
