#ifndef DHT_H
#define DHT_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для датчиков линейки DHT (DHT11, DHT22/AM2302, DHT21/AM2301).
    Однопроводной протокол, критичный к микросекундным задержкам -
    для этого нужен отдельный свободный таймер (см. пункт 2).

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       Данные (DATA) - любой GPIO, между DATA и VCC - подтягивающий резистор
       4.7-10 кОм (если его нет на самой плате датчика - поставить снаружи).
       DHT11/AM2301/AM2302 питаются от 3.3-5.5 В, проверьте свой модуль.

    2. CubeMX - таймер для микросекундных задержек
       Нужен СВОБОДНЫЙ таймер (не занятый другими задачами), считающий
       с шагом ровно 1 мкс, без прерываний - библиотека просто читает
       его счётчик.
       Timers -> TIMx -> Clock Source: Internal Clock
       Prescaler: (частота шины таймера в МГц) - 1.
           Например, если таймер тактируется от 100 МГц (типично для
           APB1/APB2 на STM32F4 с SYSCLK=100 МГц), Prescaler = 99.
           Частоту своей шины таймера смотрите в CubeMX на вкладке
           Clock Configuration.
       Counter Period (ARR): максимум (0xFFFFFFFF для 32-битного TIM2/TIM5,
           0xFFFF для остальных).
       Прерывание (NVIC) включать не нужно.

       После MX_TIMx_Init() в main.c добавить:
           HAL_TIM_Base_Start(&htimx);

    3. CubeMX - вывод DATA
       Назначить выводу в CubeMX любую функцию GPIO (например GPIO_Output) -
       это нужно только чтобы CubeMX включил тактирование порта.
       Библиотека сама переключает режим вывода между выходом и входом
       при каждом опросе датчика - настраивать Mode/Pull вручную не нужно.

    4. Файлы
       dht.h в Core/Inc, dht.c в Core/Src.
       Для CMake добавить Core/Src/dht.c в target_sources().

    5. Использование
       Dht dht;
       dhtInit(&dht, &htim2, DHT_GPIO_Port, DHT_Pin, DHT_TYPE_DHT22);

       float humidity, temperature;
       DhtStatus status = dhtRead(&dht, &humidity, &temperature);
       if (status == DHT_OK) {
           ... humidity (%), temperature (°C) ...
       }

       Чтение блокирующее и занимает около 5-25 мс. Между опросами ОДНОГО
       датчика выдерживайте паузу: не меньше 1 с для DHT11, не меньше 2 с
       для DHT22/AM2302 и DHT21/AM2301 - так требует сам датчик, более
       частый опрос даст ошибки или старые данные.

    6. Типы датчиков
       DHT_TYPE_DHT11 - целые проценты влажности и градусы (либо с одним
           знаком после запятой у некоторых ревизий - формула подходит
           для обеих ревизий).
       DHT_TYPE_DHT22 (он же AM2302) и DHT_TYPE_DHT21 (он же AM2301) -
           одинаковый формат данных, точность 0.1%, отрицательные
           температуры поддержаны.

    7. Если не работает
       DHT_TIMEOUT: датчик не ответил - проверить подключение, подтягивающий
       резистор, что выбранный таймер действительно запущен
       (HAL_TIM_Base_Start) и считает с шагом 1 мкс, а не медленнее.
       DHT_CHECKSUM_ERROR: связь есть, но данные побиты - помехи на линии,
       слишком длинный провод без экранирования, или опрос ведётся чаще,
       чем датчик успевает подготовить новые данные.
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

typedef enum {
    DHT_TYPE_DHT11 = 0,
    DHT_TYPE_DHT22, /* он же AM2302 */
    DHT_TYPE_DHT21  /* он же AM2301, формат данных как у DHT22 */
} DhtType;

typedef enum {
    DHT_OK = 0,
    DHT_TIMEOUT,        /* датчик не ответил за отведённое время */
    DHT_CHECKSUM_ERROR  /* контрольная сумма не сошлась */
} DhtStatus;

typedef struct {
    TIM_HandleTypeDef *timer; /* свободный таймер с шагом 1 мкс, уже запущен */
    GPIO_TypeDef *port;
    uint16_t pin;
    DhtType type;
} Dht;

/* Настройка. Таймер должен быть уже запущен (HAL_TIM_Base_Start) и считать
   с шагом 1 мкс - см. пункт 2 выше. */
void dhtInit(Dht *dht, TIM_HandleTypeDef *timer, GPIO_TypeDef *port,
            uint16_t pin, DhtType type);

/* Опросить датчик. Блокирующая, около 5-25 мс. Не вызывать из прерываний. */
DhtStatus dhtRead(Dht *dht, float *humidity, float *temperature);

#ifdef __cplusplus
}
#endif

#endif /* DHT_H */
