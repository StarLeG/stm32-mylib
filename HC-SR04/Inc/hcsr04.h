#ifndef HCSR04_H
#define HCSR04_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для ультразвукового дальномера HC-SR04 (5 В версия).
    Диапазон: 2-400 см, точность около 0.3 см.

    Trig и Echo - РАЗНЫЕ выводы (в отличие от DHT/1-Wire), режим
    переключать не нужно: Trig всегда выход, Echo всегда вход.
    Для измерения длительности импульса Echo нужен тот же свободный
    таймер с шагом 1 мкс, что и для DHT/DS18B20 (если уже настраивали -
    можно использовать тот же самый).

    ВАЖНО ПРО ПОДКЛЮЧЕНИЕ (5 В версия - не перепутайте со входом STM32!)

    1. Питание - строго 5 В
       HC-SR04 (обычная 5-вольтовая версия) от 3.3 В либо не работает
       вовсе, либо даёт нестабильные/заниженные показания. Запитывайте
       VCC модуля от 5 В (например, той же линии, что питает USB-UART
       переходник или внешний источник), не от 3.3 В платы.

    2. Trig (вход модуля) - проблем нет
       STM32 выдаёт 3.3 В, HC-SR04 надёжно распознаёт это как логическую
       единицу - подключать напрямую, без делителя.

    3. Echo (выход модуля) - ОБЯЗАТЕЛЕН ДЕЛИТЕЛЬ НАПРЯЖЕНИЯ!
       Модуль питается от 5 В, и вывод Echo выдаёт импульсы именно на
       5 В - это выше, чем рассчитан вход STM32 (3.3 В, даже на
       5-вольт-толерантных выводах лучше не рисковать). Поставьте
       резистивный делитель на линии Echo -> STM32:
           Echo --[1 кОм]-- вывод STM32 --[2 кОм]-- GND
       Это даёт на входе STM32 около 3.3 В при 5 В на Echo. Без делителя
       есть риск повредить вход контроллера со временем.

    4. CubeMX
       Trig - GPIO_Output, начальный уровень Low.
       Echo - GPIO_Input, без подтяжки (Pull - NoPull, делитель уже
       держит уровень).
       Таймер - см. пункт про DHT/DS18B20: Clock Source Internal Clock,
       Prescaler = (частота шины таймера в МГц) - 1, Counter Period -
       максимум, прерывание не включать, после MX_TIMx_Init() вызвать
       HAL_TIM_Base_Start(&htimx).

    5. Файлы
       hcsr04.h в Core/Inc, hcsr04.c в Core/Src.
       Для CMake добавить Core/Src/hcsr04.c в target_sources().

    6. Использование
       Hcsr04 sensor;
       hcsr04Init(&sensor, &htim2, TRIG_GPIO_Port, TRIG_Pin,
                                   ECHO_GPIO_Port, ECHO_Pin);

       float distanceCm;
       if (hcsr04Read(&sensor, &distanceCm) == HCSR04_OK) {
           ... distanceCm ...
       }

       Блокирующее, занимает обычно меньше 25 мс (при отсутствии
       препятствия - до собственного внутреннего таймаута датчика,
       около 38 мс). Не вызывайте чаще раза в 60 мс - более частый
       опрос может поймать отражённый звук предыдущего измерения
       (наводка/звон).

    7. Температурная компенсация (опционально)
       Скорость звука зависит от температуры воздуха - на больших
       расстояниях или при точных измерениях это заметно. Если рядом
       есть датчик температуры (например, DS18B20 - см. ds18b20.h):
       hcsr04ReadWithTemperature(&sensor, temperatureC, &distanceCm);

    8. Если не работает
       HCSR04_TIMEOUT сразу (эхо не начинается вовсе): проверить
       питание 5 В, подключение Trig/Echo, что таймер реально запущен.
       Показания скачут/врут: проверить делитель на Echo (пункт 3),
       убедиться, что рядом нет поверхностей под острым углом
       (ультразвук от них не отражается обратно в датчик) или мягких
       поглощающих звук материалов (ткань, поролон).
*/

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
    HCSR04_OK = 0,
    HCSR04_TIMEOUT /* эхо не пришло - нет отклика от модуля или нет
                      препятствия в диапазоне измерения */
} Hcsr04Status;

typedef struct {
    TIM_HandleTypeDef *timer; /* свободный таймер с шагом 1 мкс, уже запущен */
    GPIO_TypeDef *trigPort;
    uint16_t trigPin;
    GPIO_TypeDef *echoPort;
    uint16_t echoPin;
} Hcsr04;

/* Настройка. Таймер должен быть уже запущен (HAL_TIM_Base_Start) и
   считать с шагом 1 мкс - см. пункт 4 выше. */
void hcsr04Init(Hcsr04 *sensor, TIM_HandleTypeDef *timer,
               GPIO_TypeDef *trigPort, uint16_t trigPin,
               GPIO_TypeDef *echoPort, uint16_t echoPin);

/* Измерить расстояние, считая скорость звука фиксированной (340 м/с,
   соответствует воздуху около 15-20°C). Блокирующая, до ~25-40 мс. */
Hcsr04Status hcsr04Read(Hcsr04 *sensor, float *distanceCm);

/* То же самое, но с компенсацией скорости звука по температуре воздуха
   (°C) - точнее при значительных отклонениях от комнатной температуры. */
Hcsr04Status hcsr04ReadWithTemperature(Hcsr04 *sensor, float temperatureC,
                                      float *distanceCm);

#ifdef __cplusplus
}
#endif

#endif /* HCSR04_H */
