#ifndef DS1307_H
#define DS1307_H

#include <stdbool.h>
#include <stdio.h>
#include "stm32f1xx_hal.h"

#define DS1307_ADDRESS 0x68U

typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;
} DS1307;

typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t weekday;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} DS1307_Time;

/* Адрес — 7-битный, без сдвига. Регистры чипа не изменяются. */
HAL_StatusTypeDef DS1307_Init(DS1307 *rtc, I2C_HandleTypeDef *i2c, uint8_t address);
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

/* Считает нарастающие фронты на пине за window_ms. Пин — вход, драйвер его не настраивает. */
uint32_t DS1307_CountEdges(GPIO_TypeDef *port, uint16_t pin, uint32_t window_ms);

/* Печатает в out проверки дат, битого BCD и текущего времени, затем включает
 * меандр 1 Гц и пишет, сколько фронтов насчитано на пине за секунду. */
HAL_StatusTypeDef DS1307_RunDemo(DS1307 *rtc, GPIO_TypeDef *sqw_port, uint16_t sqw_pin, FILE *out);

#endif
