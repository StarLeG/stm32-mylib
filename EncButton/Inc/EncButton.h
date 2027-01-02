#ifndef ENCBUTTON_H
#define ENCBUTTON_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Неблокирующая библиотека для энкодера с кнопкой (STM32F4, HAL).
    Входы с подтяжкой к питанию, замыкание на землю (активный уровень - 0).
*/

/*
    КАК ПОЛЬЗОВАТЬСЯ БИБЛИОТЕКОЙ

    1. Подключение
       Кнопка: между PB12 и GND.
       Энкодер: фаза A на PB13, фаза B на PB14, общий вывод на GND.

    2. CubeMX
       PB12, PB13, PB14: GPIO_Input, Pull-up. EXTI не нужен.

    3. Файлы
       encbutton.h в Core/Inc, encbutton.c в Core/Src.
       Для CMake добавить Core/Src/encbutton.c в target_sources().

    4. main.c
       #include "encbutton.h"

       EncButton encoder;                 (глобально, без static)

       После MX_GPIO_Init():
           encButtonInit(&encoder);

       В цикле while (1):
           value += encButtonGetSteps(&encoder);
           value += 10 * encButtonGetPressedSteps(&encoder);

           uint8_t ev = encButtonGetEvents(&encoder);
           if (ev & ENCBUTTON_EVENT_CLICK)        { ... }
           if (ev & ENCBUTTON_EVENT_DOUBLE_CLICK) { ... }
           if (ev & ENCBUTTON_EVENT_LONG_PRESS)   { ... }

    5. stm32f4xx_it.c (опрос раз в 1 мс)
       #include "encbutton.h"
       extern EncButton encoder;

       void SysTick_Handler(void)
       {
           HAL_IncTick();
           encButtonTick(&encoder);       (в блоке USER CODE)
       }

    6. Функции
       encButtonInit()             инициализация, выводы по умолчанию
       encButtonInitPins()         инициализация со своими выводами
       encButtonTick()             опрос, строго раз в 1 мс
       encButtonGetSteps()         щелчки без нажатия, со сбросом
       encButtonGetPressedSteps()  щелчки с нажатой кнопкой, со сбросом
       encButtonGetEvents()        маска событий, со сбросом
       encButtonIsPressed()        true, пока кнопка удерживается

    7. События
       Результат encButtonGetEvents() читать один раз за проход цикла
       и проверять все нужные флаги в сохраненной переменной.
       CLICK приходит после паузы ENCBUTTON_DOUBLE_CLICK_MS.
       LONG_PRESS выдается один раз, пока кнопка еще удерживается.
       Если крутили с нажатой кнопкой, клик и удержание не выдаются.

    8. Второй энкодер (выводы для примера, настроить их в CubeMX)
       EncButton encoder2;
       encButtonInitPins(&encoder2,
                         (EncButtonPin){ GPIOC, GPIO_PIN_0 },    кнопка
                         (EncButtonPin){ GPIOC, GPIO_PIN_1 },    фаза A
                         (EncButtonPin){ GPIOC, GPIO_PIN_2 });   фаза B
       Для него тоже вызывать encButtonTick(&encoder2).

    9. Если что-то не так
       Направление обратное: поменять местами фазы A и B.
       Значение меняется через щелчок: ENCBUTTON_STEPS_PER_CLICK = 2.
       Ничего не происходит: проверить вызов encButtonTick().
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

/* ---------- Выводы по умолчанию (можно переопределить до подключения файла
              или через определения компилятора) ---------- */
#ifndef KEY
#define KEY         GPIO_PIN_12
#endif
#ifndef KEY_PORT
#define KEY_PORT    GPIOB
#endif
#ifndef ENC_A
#define ENC_A       GPIO_PIN_13
#endif
#ifndef ENC_A_PORT
#define ENC_A_PORT  GPIOB
#endif
#ifndef ENC_B
#define ENC_B       GPIO_PIN_14
#endif
#ifndef ENC_B_PORT
#define ENC_B_PORT  GPIOB
#endif

/* ---------- Настройки (время в мс) ---------- */
#define ENCBUTTON_DEBOUNCE_MS      20U   /* антидребезг кнопки */
#define ENCBUTTON_LONG_PRESS_MS    700U  /* длинное нажатие */
#define ENCBUTTON_DOUBLE_CLICK_MS  300U  /* пауза для двойного клика */
#define ENCBUTTON_STEPS_PER_CLICK  4     /* переходов на один щелчок: 4 или 2 */

/* ---------- События кнопки (битовые флаги) ---------- */
typedef enum {
    ENCBUTTON_EVENT_NONE         = 0,
    ENCBUTTON_EVENT_PRESS        = 1 << 0, /* кнопка нажата */
    ENCBUTTON_EVENT_RELEASE      = 1 << 1, /* кнопка отпущена */
    ENCBUTTON_EVENT_CLICK        = 1 << 2, /* одиночный клик */
    ENCBUTTON_EVENT_DOUBLE_CLICK = 1 << 3, /* двойной клик */
    ENCBUTTON_EVENT_LONG_PRESS   = 1 << 4  /* длинное нажатие */
} EncButtonEvent;

/* Описание одного вывода */
typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
} EncButtonPin;

/* Состояние одного энкодера. Поля напрямую не изменять. */
typedef struct {
    EncButtonPin key;
    EncButtonPin a;
    EncButtonPin b;

    /* энкодер */
    uint8_t encState;               /* предыдущее состояние A/B */
    int8_t encAccum;                /* накопленные переходы */
    volatile int16_t steps;         /* щелчки без нажатой кнопки */
    volatile int16_t pressedSteps;  /* щелчки с нажатой кнопкой */

    /* кнопка */
    bool pressed;                   /* состояние после антидребезга */
    bool longFired;                 /* длинное нажатие уже выдано */
    bool rotatedWhilePressed;       /* крутили во время нажатия */
    uint8_t debounceTimer;
    uint8_t clickCount;
    uint16_t holdTimer;
    uint16_t clickTimer;
    volatile uint8_t events;

    bool initialized;
} EncButton;

/* Инициализация с выводами по умолчанию. Вызывать после MX_GPIO_Init(). */
void encButtonInit(EncButton *self);

/* Инициализация с произвольными выводами */
void encButtonInitPins(EncButton *self,
                       EncButtonPin key, EncButtonPin a, EncButtonPin b);

/* Опрос. Вызывать строго раз в 1 мс (SysTick или таймер). */
void encButtonTick(EncButton *self);

/* Вернуть щелчки без нажатия (+ по часовой, - против) и обнулить счетчик */
int16_t encButtonGetSteps(EncButton *self);

/* Вернуть щелчки с нажатой кнопкой и обнулить счетчик */
int16_t encButtonGetPressedSteps(EncButton *self);

/* Вернуть накопленные события (маска EncButtonEvent) и сбросить их */
uint8_t encButtonGetEvents(EncButton *self);

/* true, пока кнопка удерживается */
bool encButtonIsPressed(const EncButton *self);

#ifdef __cplusplus
}
#endif

#endif /* ENCBUTTON_H */
