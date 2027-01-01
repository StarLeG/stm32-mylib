/* Пример: плавное качание одного серво (например, SG90) от 0 до 180° и
   обратно, плюс разовая калибровка диапазона импульса.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "servo.h"

extern TIM_HandleTypeDef htim3; /* таймер с каналом ШИМ, настроенным на 50 Гц */

/* USER CODE BEGIN PV */
static Servo servo;

float servoAngle = 0.0f;
int8_t servoDirection = 1; /* 1 - увеличиваем угол, -1 - уменьшаем */
/* USER CODE END PV */

/* Вызвать после MX_TIM3_Init() */
void servoSetup(void)
{
    /* начальные границы - ориентир для этих моделей, см. пункт 6 в servo.h.
       Если серво не докручивает до упора или скрежещет за ним -
       подберите точнее через servoCalibrate() ниже. */
    servoInit(&servo, &htim3, TIM_CHANNEL_1, 500, 2400);
}

/* Вызывать в цикле while (1), например раз в 20 мс */
void servoSweepUpdate(void)
{
    servoAngle += (float)servoDirection * 2.0f; /* шаг 2° за вызов */

    if (servoAngle >= 180.0f) {
        servoAngle = 180.0f;
        servoDirection = -1;
    } else if (servoAngle <= 0.0f) {
        servoAngle = 0.0f;
        servoDirection = 1;
    }

    servoSetAngle(&servo, servoAngle);

    HAL_Delay(20);
}

/*
    Разовая калибровка диапазона хода для конкретного экземпляра серво.
    Вызвать один раз через отладчик (или по кнопке), глядя, докручивает ли
    серво реально до механических упоров без скрежета. Меняйте аргументы
    servoSetPulseUs() шагами по 50 мкс, пока не найдёте реальные границы,
    затем используйте их в servoInit().
*/
void servoCalibrateDemo(void)
{
    servoSetPulseUs(&servo, 1500); /* середина */
    HAL_Delay(1000);
    servoSetPulseUs(&servo, 500);  /* пробуем нижнюю границу */
    HAL_Delay(1000);
    servoSetPulseUs(&servo, 2400); /* пробуем верхнюю границу */
    HAL_Delay(1000);
}
