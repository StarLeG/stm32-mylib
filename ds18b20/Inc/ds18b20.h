#ifndef DS18B20_H
#define DS18B20_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для термометров DS18B20 (шина 1-Wire). Поддержаны несколько
    датчиков на одной линии (поиск ROM-кодов и адресация по ним).

    Протокол критичен к микросекундным задержкам - как и DHT, нужен
    отдельный свободный таймер с шагом 1 мкс (без прерываний).

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       DQ (данные) - любой GPIO, между DQ и VCC - подтягивающий резистор
       4.7 кОм (часто уже есть на готовых модулях с DS18B20).
       Библиотека рассчитана на обычное (не "паразитное") питание - то
       есть у датчика отдельно подключены VDD, GND и DQ (3 провода).
       Паразитное питание (только DQ и GND, без VDD) требует отдельной
       сильной подтяжки на время преобразования - эта библиотека её не
       реализует, так подключать датчики с ней ненадёжно.

    2. CubeMX - таймер для микросекундных задержек
       Нужен СВОБОДНЫЙ таймер с шагом 1 мкс, без прерываний - так же,
       как для библиотеки dht.h (если уже настраивали её - подойдёт тот
       же таймер, библиотеки его не занимают монопольно).
       Timers -> TIMx -> Clock Source: Internal Clock
       Prescaler: (частота шины таймера в МГц) - 1 (например, 99 при 100 МГц)
       Counter Period (ARR): максимум
       Прерывание не включать.
       После MX_TIMx_Init() в main.c: HAL_TIM_Base_Start(&htimx);

    3. CubeMX - вывод DQ
       Назначить выводу любую функцию GPIO (например GPIO_Output) - только
       чтобы CubeMX включил тактирование порта. Библиотека сама
       переключает направление вывода на лету через регистры GPIO
       (без HAL_GPIO_Init - на шине 1-Wire переключений слишком много,
       чтобы делать это через полную переинициализацию на каждый бит).

    4. Файлы
       ds18b20.h в Core/Inc, ds18b20.c в Core/Src.
       Для CMake добавить Core/Src/ds18b20.c в target_sources().

    5. Один датчик на линии - самый простой способ
       Ds18b20Bus bus;
       ds18b20Init(&bus, &htim2, DS_GPIO_Port, DS_Pin);

       float temperature;
       DsStatus status = ds18b20ReadOne(&bus, &temperature);
       if (status == DS_OK) { ... temperature, °C ... }

       Блокирующая, занимает около 750 мс (время преобразования при
       разрешении по умолчанию 12 бит) - вызывайте не чаще раза в секунду.

    6. Несколько датчиков на одной линии
       uint8_t sensors[8][8]; массив ROM-кодов, до 8 датчиков
       uint8_t count = ds18b20Search(&bus, sensors, 8);
                        вызвать один раз при старте - найдёт все датчики

       Дальше для каждого опроса (эффективнее, чем по одному):
       ds18b20StartConvert(&bus, NULL);    NULL - запустить преобразование
                                           СРАЗУ у всех датчиков на линии
       HAL_Delay(ds18b20ConversionTimeMs(12));

       for (uint8_t i = 0; i < count; i++) {
           float temperature;
           DsStatus st = ds18b20ReadTemperature(&bus, sensors[i], &temperature);
           if (st == DS_OK) { ... temperature с датчика sensors[i] ... }
       }

    7. Разрешение (точность/скорость)
       ds18b20SetResolution(&bus, sensors[i], 10); 9..12 бит
       Чем меньше бит, тем быстрее преобразование (93.75 мс при 9 битах,
       750 мс при 12). Точность: 12 бит - 0.0625 °C, 9 бит - 0.5 °C.
       rom == NULL в любой функции - адресовать ВСЕ датчики на линии разом
       (удобно для общих команд вроде запуска преобразования или если
       датчик на линии заведомо один).

    8. Если не работает
       DS_NO_DEVICE: нет отклика на сброс линии - проверить подключение,
       подтягивающий резистор, что таймер действительно запущен и считает
       с шагом 1 мкс.
       DS_CRC_ERROR: связь есть, но данные побиты - помехи, длинный
       провод без экранирования, слишком много датчиков на одной линии
       без усиления сигнала повторителем.
       ds18b20Search() находит не все датчики: увеличьте maxCount
       (по умолчанию в примере - 8), либо на линии действительно
       присутствуют посторонние устройства 1-Wire другого типа.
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
    DS_OK = 0,
    DS_NO_DEVICE,      /* нет отклика на сброс линии (presence pulse) */
    DS_CRC_ERROR,      /* контрольная сумма не сошлась */
    DS_INVALID_PARAM   /* например, недопустимое разрешение */
} DsStatus;

typedef struct {
    TIM_HandleTypeDef *timer; /* свободный таймер с шагом 1 мкс, уже запущен */
    GPIO_TypeDef *port;
    uint16_t pin;
    uint32_t pinShift; /* позиция бита в MODER, вычисляется в ds18b20Init() */
} Ds18b20Bus;

/* Настройка. Таймер должен быть уже запущен (HAL_TIM_Base_Start) и считать
   с шагом 1 мкс - см. пункт 2 выше. */
void ds18b20Init(Ds18b20Bus *bus, TIM_HandleTypeDef *timer,
                 GPIO_TypeDef *port, uint16_t pin);

/*
    Найти все датчики на линии, записать их ROM-коды (по 8 байт) в
    romCodes, не больше maxCount штук. Возвращает, сколько реально найдено.
    Вызывать один раз при старте, не в каждом цикле опроса.
*/
uint8_t ds18b20Search(Ds18b20Bus *bus, uint8_t romCodes[][8], uint8_t maxCount);

/*
    Начать преобразование температуры. rom == NULL - у всех датчиков на
    линии сразу (удобно, когда датчик один, или чтобы запустить все
    разом перед поочерёдным чтением). После вызова нужно подождать
    ds18b20ConversionTimeMs() перед чтением результата.
*/
DsStatus ds18b20StartConvert(Ds18b20Bus *bus, const uint8_t rom[8]);

/* Прочитать результат последнего преобразования у одного датчика.
   rom == NULL работает, только если на линии ровно один датчик. */
DsStatus ds18b20ReadTemperature(Ds18b20Bus *bus, const uint8_t rom[8],
                                float *temperature);

/* Удобный блокирующий вызов "всё сразу" для ЕДИНСТВЕННОГО датчика на
   линии: преобразование (12 бит) + ожидание + чтение. Около 750 мс. */
DsStatus ds18b20ReadOne(Ds18b20Bus *bus, float *temperature);

/* Задать разрешение 9..12 бит для одного датчика (rom) или для всех
   сразу (rom == NULL). Влияет на время преобразования и точность. */
DsStatus ds18b20SetResolution(Ds18b20Bus *bus, const uint8_t rom[8],
                              uint8_t bits);

/* Время преобразования в мс для заданного разрешения (9..12 бит) */
uint16_t ds18b20ConversionTimeMs(uint8_t bits);

#ifdef __cplusplus
}
#endif

#endif /* DS18B20_H */
