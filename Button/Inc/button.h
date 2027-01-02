#ifndef BUTTON_H
#define BUTTON_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для одной кнопки: антидребезг, клик, двойной клик,
    долгое нажатие. Отдельно от энкодера (см. encbutton.h) - для обычной
    кнопки без вращающейся части.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       Кнопка замыкает вывод на GND, нужна подтяжка к питанию (Pull-up) -
       это вариант по умолчанию (activeLow = true).
       Если кнопка у вас замыкает вывод на VCC (подтяжка к GND,
       Pull-down) - передайте activeLow = false при инициализации.

    2. CubeMX
       Вывод - GPIO_Input. Pull: Pull-up (если activeLow = true) или
       Pull-down (если activeLow = false).

    3. Файлы
       button.h в Core/Inc, button.c в Core/Src.
       Для CMake добавить Core/Src/button.c в target_sources().

    4. Использование
       Button btn;
       buttonInit(&btn, BTN_GPIO_Port, BTN_Pin, true);   true - activeLow

       Раз в 1 мс, из SysTick_Handler:
           buttonTick(&btn);

       В цикле while (1):
           uint8_t events = buttonGetEvents(&btn);

           if (events & BUTTON_EVENT_CLICK)        { ... одиночный клик ... }
           if (events & BUTTON_EVENT_DOUBLE_CLICK) { ... двойной клик ... }
           if (events & BUTTON_EVENT_LONG_PRESS)   { ... удержание ... }

           if (buttonIsPressed(&btn)) { ... кнопка сейчас зажата ... }

    5. События
       Результат buttonGetEvents() читать один раз за проход цикла и
       проверять все нужные флаги в сохранённой переменной - при чтении
       накопленные события сбрасываются.
       CLICK выдаётся после паузы BUTTON_DOUBLE_MS - то есть не сразу
       по отпусканию, а после того, как стало ясно, что второго клика
       не будет.
       LONG_PRESS выдаётся один раз, пока кнопка ещё удерживается; после
       него клик/двойной клик по отпусканию уже не считается.

    6. Несколько кнопок
       Для каждой кнопки - своя структура Button и свой вызов buttonTick()
       в SysTick_Handler.

    7. Если не работает
       События не приходят вовсе: проверить activeLow и Pull в CubeMX -
       частая ошибка - кнопка физически работает наоборот тому, что
       задано в buttonInit().
       Ложные клики при нажатии: увеличьте BUTTON_DEBOUNCE_MS (по
       умолчанию 20 мс) - возможно, у кнопки сильный дребезг контактов.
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

/* Настройки (можно переопределить в параметрах компилятора) */
#ifndef BUTTON_DEBOUNCE_MS
#define BUTTON_DEBOUNCE_MS 20U  /* антидребезг */
#endif
#ifndef BUTTON_LONG_MS
#define BUTTON_LONG_MS 600U     /* долгое нажатие */
#endif
#ifndef BUTTON_DOUBLE_MS
#define BUTTON_DOUBLE_MS 300U   /* пауза для распознавания двойного клика */
#endif

/* События (битовые флаги) */
#define BUTTON_EVENT_PRESS        (1U << 0) /* кнопка нажата */
#define BUTTON_EVENT_RELEASE      (1U << 1) /* кнопка отпущена */
#define BUTTON_EVENT_CLICK        (1U << 2) /* одиночный клик */
#define BUTTON_EVENT_DOUBLE_CLICK (1U << 3) /* двойной клик */
#define BUTTON_EVENT_LONG_PRESS   (1U << 4) /* долгое нажатие */

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    bool activeLow;

    bool rawPressed;
    volatile bool pressed;
    bool longSent;
    uint8_t clickCount;
    uint32_t rawChangeTime;
    uint32_t pressTime;
    uint32_t releaseTime;
    volatile uint8_t events;
} Button;

/* Инициализация. activeLow = true - кнопка замыкает на GND (обычный
   случай с Pull-up), false - замыкает на VCC (Pull-down). */
void buttonInit(Button *btn, GPIO_TypeDef *port, uint16_t pin, bool activeLow);

/* Опрос вывода. Вызывать каждую 1 мс. */
void buttonTick(Button *btn);

/* Накопленные события BUTTON_EVENT_*, после чтения сбрасываются */
uint8_t buttonGetEvents(Button *btn);

/* true, пока кнопка физически удерживается (уже после антидребезга) */
bool buttonIsPressed(const Button *btn);

#ifdef __cplusplus
}
#endif

#endif /* BUTTON_H */
