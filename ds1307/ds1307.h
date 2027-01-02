/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для часов реального времени DS1307 (I2C).
    Чтение/запись времени, работа с RAM, генератор импульсов SQW.
*/

/*
    КАК ПОЛЬЗОВАТЬСЯ БИБЛИОТЕКОЙ

    1. Подключение
       DS1307 подключается через I2C к адресу 0x68.
       VBAT (питание от батарейки) обязательно для сохранения времени при отключении питания.

    2. CubeMX
       I2C1 (или другой): Enable, Analog Mode disabled.
       Пины SCL/SDA: GPIO_AF4_I2C, Pull-up.

    3. Файлы
       ds1307.h и ds1307.c в проекте.
       Для CMake добавить ds1307.c в target_sources().

    4. main.c
       #include "ds1307.h"

       DS1307 rtc;                 (глобально, без static)

       После MX_I2C_Init():
           DS1307_Init(&rtc, I2C1);

       В цикле while (1):
           DS1307_Time t;
           if (DS1307_GetTime(&rtc, &t)) {
               // время получено
           }

           uint8_t ev = DS1307_GetEvents(&rtc);
           if (ev & DS1307_EVENT_OSC_STOPPED) {
               // генератор остановился (пропало VBAT)
           }

    5. I2C_Init()
       Инициализация I2C, вызывать после MX_I2C_Init().

    6. Функции
       DS1307_Init()              инициализация структуры и проверка BCD
       DS1307_GetTime()           чтение времени (24-часовой формат)
       DS1307_SetTime()           запись времени с валидацией дат
       DS1307_WeekdayName()       имя дня недели по номеру
       DS1307_OscillatorStopped() проверка бит CH (останов генератора)
       DS1307_Start()             сброс бит CH (генератор идёт)
       DS1307_Halt()              установка бит CH (генератор остановлен)
       DS1307_ReadRam()           чтение RAM чипа (56 байт)
       DS1307_WriteRam()          запись в RAM
       DS1307_SetSquareWave()     настройка генератора импульсов SQW
       DS1307_CountEdges()        подсчёт фронтов на пине
       DS1307_RunDemo()            демонстрация работы (для тестов)
*/

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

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

#define DS1307_ADDRESS 0x68U

/* Структура для хранения времени */
typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t weekday;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} DS1307_Time;

/* Структура часов реального времени */
typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;
} DS1307;

/* ---------- Макросы настроек ---------- */

/*
    DS1307_DEBOUNCE_MS
    Задержка после чтения времени (для debounce при опросах).
    По умолчанию 0 (не используется).
*/
#ifndef DS1307_DEBOUNCE_MS
#define DS1307_DEBOUNCE_MS 0U
#endif

/* ---------- Макросы по умолчанию ---------- */

/* Адрес чипа по умолчанию (можно переопределить перед включением заголовка) */
#ifndef DS1307_ADDRESS
#define DS1307_ADDRESS 0x68U
#endif

/* ---------- Инициализация и время ---------- */

/* Адрес — 7-битный, без сдвига. Регистры чипа не изменяются. */
HAL_StatusTypeDef DS1307_Init(DS1307 *rtc, I2C_HandleTypeDef *i2c);
/* Семь регистров от 0x00 читаются одним обменом. Часы всегда 24-часовые,
 * год — две цифры 0..99. Бит CH на возвращаемые секунды не влияет.
 * Некорректный BCD и невозможная дата дают HAL_ERROR, буфер не меняется. */
HAL_StatusTypeDef DS1307_GetTime(const DS1307 *rtc, DS1307_Time *time);
/* Значения вне диапазона и невозможная дата отклоняются до передачи.
 * Февраль — 29 дней в високосном году. Бит CH остаётся опущенным. */
HAL_StatusTypeDef DS1307_SetTime(const DS1307 *rtc, const DS1307_Time *time);
/* 1..7 → "Mon","Tue","Wed","Thu","Fri","Sat","Sun". Иное значение даёт NULL. */
const char *DS1307_WeekdayName(uint8_t weekday);
/* Бит CH регистра секунд: генератор стоит после пропажи питания VBAT. */
HAL_StatusTypeDef DS1307_OscillatorStopped(const DS1307 *rtc, bool *stopped);
/* Сбрасывает бит CH, не меняя секунды. */
HAL_StatusTypeDef DS1307_Start(const DS1307 *rtc);
/* Поднимает бит CH и останавливает генератор. */
HAL_StatusTypeDef DS1307_Halt(const DS1307 *rtc);

/* ---------- Работа с RAM ---------- */

#define DS1307_RAM_SIZE 56U

typedef enum {
    DS1307_SQW_OFF,
    DS1307_SQW_1HZ,
    DS1307_SQW_4096HZ,
    DS1307_SQW_8192HZ,
    DS1307_SQW_32768HZ
} DS1307_Rate;

/* Регистры 0x08..0x3F. Смещение и длина за пределами 56 байт отклоняются. */
HAL_StatusTypeDef DS1307_ReadRam(const DS1307 *rtc, uint8_t offset, uint8_t *data, uint8_t length);
HAL_StatusTypeDef DS1307_WriteRam(const DS1307 *rtc, uint8_t offset, const uint8_t *data,
                                  uint8_t length);
/* OFF опускает SQWE и оставляет выход низким. Остальные включают меандр
 * и не поднимают статический уровень OUT. */
HAL_StatusTypeDef DS1307_SetSquareWave(const DS1307 *rtc, DS1307_Rate rate);

/* ---------- Генератор импульсов и подсчёт фронтов ---------- */

/* Считает нарастающие фронты на пине за window_ms. Пин — вход, драйвер его не настраивает. */
uint32_t DS1307_CountEdges(GPIO_TypeDef *port, uint16_t pin, uint32_t window_ms);

/* ---------- Демонстрация ---------- */

/* Печатает в out проверки дат, битого BCD и текущего времени, затем включает
 * меандр 1 Гц и пишет, сколько фронтов насчитано на пине за секунду. */
HAL_StatusTypeDef DS1307_RunDemo(DS1307 *rtc, GPIO_TypeDef *sqw_port, uint16_t sqw_pin, FILE *out);

#endif
