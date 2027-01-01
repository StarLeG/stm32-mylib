/* Пример: ПИД-регулятор температуры управляет нагревателем через реле
   (время-пропорциональное регулирование вместо аппаратного ШИМ).
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "pid.h"
#include "pwm_relay.h"

/* USER CODE BEGIN PV */
static Pid heaterPid;
static PwmRelay heaterRelay;

float heaterSetpoint = 60.0f; /* желаемая температура, °C */
float heaterMeasured;         /* сюда кладите реальное значение с датчика */
float heaterOutput;           /* выход ПИД, 0..100%, для отладки */
/* USER CODE END PV */

#define PID_PERIOD_S 1.0f /* ПИД считается раз в секунду */

/* Вызвать после MX_GPIO_Init() */
void heaterControlSetup(void)
{
    /* границы выхода ПИД - 0..100%, это и есть скважность реле */
    pidInit(&heaterPid, 5.0f, 0.1f, 0.0f, 0.0f, 100.0f);

    /* период ШИМ реле - 10 с, минимальный импульс - 300 мс
       (подберите под паспорт вашего реле) */
    pwmRelayInit(&heaterRelay, HEATER_RELAY_GPIO_Port, HEATER_RELAY_Pin,
                false, 10000, 300);
                /* activeHigh = false - подставьте true, если ваш модуль
                   реле активен по высокому уровню, см. pwm_relay.h */
}

/* Вызывать раз в PID_PERIOD_S (1 с), например по счётчику в цикле while(1) */
void heaterPidUpdate(void)
{
    heaterOutput = pidCompute(&heaterPid, heaterSetpoint, heaterMeasured,
                             PID_PERIOD_S);
    pwmRelaySetDuty(&heaterRelay, heaterOutput);
}

/* Вызывать в цикле while (1) как можно чаще - решает, когда щёлкнуть реле */
void heaterRelayPoll(void)
{
    pwmRelayUpdate(&heaterRelay);
}
