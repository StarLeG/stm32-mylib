#ifndef PWM_RELAY_H
#define PWM_RELAY_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Низкочастотный ШИМ для управления реле (время-пропорциональное
    регулирование - классический способ подать на реле "аналоговую"
    мощность 0-100%, включая и выключая его на разную долю длинного
    периода). НЕ аппаратный ШИМ таймера - для механического реле частота
    в килогерцы убьёт его за секунды. Период здесь измеряется в
    секундах/сотнях миллисекунд, а не в микросекундах.

    Обычно используется как исполнительный элемент для ПИД-регулятора
    (см. библиотеку pid.h) или просто как плавная "яркость"/"мощность"
    для нагрузки, управляемой через реле или твердотельное реле (SSR).

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       IN реле -> любой GPIO.
       МНОГИЕ дешёвые модули реле (с оптопарой) - АКТИВНЫ ПО НИЗКОМУ
       УРОВНЮ: на IN подан 0 В - реле включено, 3.3/5 В - выключено.
       Проверьте свой модуль (на слух по щелчку или мультиметром),
       иначе реле будет включаться, когда вы думаете, что выключаете.
       Это и есть параметр activeHigh при инициализации.

    2. CubeMX
       Вывод под реле - обычный GPIO_Output. Аппаратный таймер не нужен -
       библиотека отсчитывает время через HAL_GetTick().

    3. Файлы
       pwm_relay.h в Core/Inc, pwm_relay.c в Core/Src.
       Для CMake добавить Core/Src/pwm_relay.c в target_sources().

    4. Использование
       PwmRelay relay;
       pwmRelayInit(&relay, RELAY_GPIO_Port, RELAY_Pin,
                    false,   -- activeHigh: false, если модуль активен по низкому уровню
                    5000,    -- период ШИМ, мс (для обычного реле - секунды, не миллисекунды!)
                    200);    -- минимальная длительность вкл/выкл, мс (защита контактов реле)

       pwmRelaySetDuty(&relay, 35.0f);   -- 35% мощности (0..100)

       В цикле while (1), вызывать почаще (минимум раз в minPulseMs/2-5):
           pwmRelayUpdate(&relay);

    5. Как выбрать период
       Чем больше тепловая/механическая инерция объекта, тем длиннее
       может быть период без заметных колебаний - для нагревателя с
       приличной массой подходит 2-20 с. Для твердотельного реле (SSR,
       без механических контактов) период можно сделать короче (0.1-1 с) -
       у него нет механического износа.
       Механическое реле - чем короче период, тем быстрее исчерпается
       его ресурс переключений (обычно не больше сотен тысяч циклов) -
       не делайте период короче пары секунд без крайней необходимости.

    6. Защита контактов (minPulseMs)
       Если из-за заданной скважности включение или выключение должно
       длиться короче minPulseMs, библиотека сама округляет скважность
       до 0% или 100% на этот период - реле не дёргается короткими
       импульсами, которые оно физически не успевает отработать.

    7. Совместно с ПИД-регулятором (pid.h)
       float output = pidCompute(&pid, setpoint, measurement, dt); -- 0..100
       pwmRelaySetDuty(&relay, output);

    8. Если не работает
       Реле щёлкает в противофазе (включается, когда должно быть
       выключено): неверно указан activeHigh, см. пункт 1.
       Реле трещит/дребезжит на малых скважностях: увеличьте minPulseMs
       или увеличьте период (periodMs).
*/

#include <stdbool.h>
#include <stdint.h>

#if defined(STM32F0xx)
#include "stm32f0xx_hal.h"
#elif defined(STM32F1xx)
#include "stm32f1xx_hal.h"
#elif defined(STM32F2xx)
#include "stm32f2xx_hal.h"
#elif defined(STM32F3xx)
#include "stm32f3xx_hal.h"
#elif defined(STM32F4xx)
#include "stm32f4xx_hal.h"
#elif defined(STM32F7xx)
#include "stm32f7xx_hal.h"
#elif defined(STM32G0xx)
#include "stm32g0xx_hal.h"
#elif defined(STM32G4xx)
#include "stm32g4xx_hal.h"
#elif defined(STM32H7xx)
#include "stm32h7xx_hal.h"
#elif defined(STM32L0xx)
#include "stm32l0xx_hal.h"
#elif defined(STM32L1xx)
#include "stm32l1xx_hal.h"
#elif defined(STM32L4xx)
#include "stm32l4xx_hal.h"
#elif defined(STM32L5xx)
#include "stm32l5xx_hal.h"
#elif defined(STM32U5xx)
#include "stm32u5xx_hal.h"
#elif defined(STM32WBxx)
#include "stm32wbxx_hal.h"
#elif defined(STM32WLxx)
#include "stm32wlxx_hal.h"
#else
#error "Unsupported STM32 family"
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    bool activeHigh;

    uint32_t periodMs;
    uint32_t minPulseMs; /* минимальная длительность вкл/выкл, 0 - без ограничения */

    float dutyPercent;       /* 0..100 */
    uint32_t cycleStartTick;
} PwmRelay;

/*
    Инициализация. activeHigh - полярность включения реле (см. пункт 1).
    periodMs - период ШИМ в мс (для реле обычно секунды - 2000-20000).
    minPulseMs - минимальная длительность включения/выключения в мс,
    0 отключает защиту. Реле сразу выставляется в выключенное состояние.
*/
void pwmRelayInit(PwmRelay *relay, GPIO_TypeDef *port, uint16_t pin,
                  bool activeHigh, uint32_t periodMs, uint32_t minPulseMs);

/* Задать скважность, 0..100 (%). Округляется до 0/100, если реальная
   длительность вкл/выкл вышла бы короче minPulseMs. */
void pwmRelaySetDuty(PwmRelay *relay, float dutyPercent);

/* Вызывать почаще в цикле while(1) - сама решает, когда переключить реле */
void pwmRelayUpdate(PwmRelay *relay);

#ifdef __cplusplus
}
#endif

#endif /* PWM_RELAY_H */
