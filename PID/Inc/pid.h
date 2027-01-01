#ifndef PID_H
#define PID_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    ПИД-регулятор с защитой от перегрузки интегратора (anti-windup).
    Чистый C, без HAL - подходит для любого МК, не только STM32.
    Использует float (на STM32F4 есть аппаратный FPU, Cortex-M4F).

    КАК ПОЛЬЗОВАТЬСЯ

    1. Файлы
       pid.h в Core/Inc, pid.c в Core/Src.
       Для CMake добавить Core/Src/pid.c в target_sources().

    2. Создание регулятора
       Pid pid;
       pidInit(&pid, 2.0f, 0.5f, 0.1f, 0.0f, 100.0f);
                     Kp,   Ki,   Kd,  нижняя и верхняя граница выхода

       Границы outMin/outMax - это и есть предел выхода (например, скважность
       ШИМ 0..100%). Они же ограничивают интегральную составляющую -
       в этом и состоит anti-windup: интеграл не может "накопиться" больше,
       чем способен компенсировать сам выход.

    3. Вызов на каждом шаге регулирования (фиксированный период, например
       из таймерного прерывания раз в 10 мс)
       float output = pidCompute(&pid, setpoint, measurement, dt);
                                         уставка    текущее    период
                                                    значение   в секундах

       dt - именно в секундах (0.01f для 10 мс), не в миллисекундах.
       Период должен быть примерно постоянным - от него зависят Ki и Kd.

    4. Смена коэффициентов и пределов на ходу
       pidSetTunings(&pid, newKp, newKi, newKd);
       pidSetLimits(&pid, newMin, newMax);    -- тоже подрезает накопленный
                                                  интеграл под новые границы

    5. Сброс (например, перед повторным запуском режима регулирования)
       pidReset(&pid);   обнуляет интеграл и историю измерений,
                         коэффициенты и пределы не трогает

    6. Частые ошибки
       Регулятор "трясёт" или идёт в разнос: уменьшите Kd или увеличьте
       период вызова - дифференциальная составляющая чувствительна к шуму
       измерения.
       Выход долго не доходит до уставки после смены режима: не забывайте
       вызывать pidReset() при старте нового цикла регулирования, иначе
       используется интеграл от предыдущего запуска.
*/

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float kp;
    float ki;
    float kd;

    float outMin;
    float outMax;

    float integral;
    float prevMeasurement;
    bool firstRun;
} Pid;

/* Инициализация. outMin должен быть меньше outMax. */
void pidInit(Pid *pid, float kp, float ki, float kd, float outMin, float outMax);

/* Посчитать управляющее воздействие для одного шага, dt - период в секундах */
float pidCompute(Pid *pid, float setpoint, float measurement, float dt);

/* Сменить коэффициенты без потери накопленного интеграла */
void pidSetTunings(Pid *pid, float kp, float ki, float kd);

/* Сменить пределы выхода; накопленный интеграл сразу подрезается под них */
void pidSetLimits(Pid *pid, float outMin, float outMax);

/* Обнулить интеграл и историю измерений (коэффициенты и пределы не трогает) */
void pidReset(Pid *pid);

#ifdef __cplusplus
}
#endif

#endif /* PID_H */
