#include "ds1307.h"

#include <stdio.h>

enum {
    DS1307_REG_SECONDS = 0x00,
    DS1307_REG_CONTROL = 0x07,
    DS1307_REG_RAM = 0x08,
    DS1307_TIME_SIZE = 7,
    DS1307_CLOCK_HALT = 0x80,
    DS1307_HOUR_12_24 = 0x40,
    DS1307_HOUR_PM = 0x20,
    DS1307_SQWE = 0x10,
    DS1307_TIMEOUT_MS = 20
};

static uint8_t to_bcd(uint8_t value)
{
    return (uint8_t)(((value / 10U) << 4) | (value % 10U));
}

static uint8_t from_bcd(uint8_t value)
{
    return (uint8_t)((value >> 4) * 10U + (value & 0x0FU));
}

/* В 12-часовом режиме бит 5 — это AM/PM, а не десятки: 12 AM даёт 0, 12 PM даёт 12. */
static uint8_t hours_from_reg(uint8_t reg)
{
    if ((reg & DS1307_HOUR_12_24) == 0) {
        return from_bcd(reg);
    }
    uint8_t hour = from_bcd(reg & 0x1FU);
    if (hour == 12U) {
        hour = 0;
    }
    if ((reg & DS1307_HOUR_PM) != 0) {
        hour = (uint8_t)(hour + 12U);
    }
    return hour;
}

static bool ready(const DS1307 *rtc)
{
    return rtc != NULL && rtc->i2c != NULL;
}

static bool in_range(uint8_t value, uint8_t low, uint8_t high)
{
    return value >= low && value <= high;
}

/* Год — две цифры, окно 2000..2099. Високосный каждый четвёртый, 2000 тоже. */
static bool leap_year(uint8_t year)
{
    return year % 4U == 0U;
}

static uint8_t days_in_month(uint8_t month, uint8_t year)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2U && leap_year(year)) {
        return 29;
    }
    return days[month - 1U];
}

/* Тетрада BCD больше 9 — это уже не цифра, а мусор из регистра. */
static bool bcd_digit(uint8_t value)
{
    return (value & 0x0FU) <= 9U;
}

static bool time_valid(const DS1307_Time *time)
{
    return time != NULL &&
           in_range(time->seconds, 0, 59) && in_range(time->minutes, 0, 59) &&
           in_range(time->hours, 0, 23) && in_range(time->weekday, 1, 7) &&
           in_range(time->month, 1, 12) && in_range(time->year, 0, 99) &&
           in_range(time->day, 1, days_in_month(time->month, time->year));
}

static HAL_StatusTypeDef decode_time(const uint8_t raw[DS1307_TIME_SIZE], DS1307_Time *time)
{
    uint8_t hours_bcd = (raw[2] & DS1307_HOUR_12_24) == 0 ? raw[2] : (uint8_t)(raw[2] & 0x1FU);
    if (!bcd_digit(raw[0]) || !bcd_digit(raw[1]) || !bcd_digit(hours_bcd) || !bcd_digit(raw[3]) ||
        !bcd_digit(raw[4]) || !bcd_digit(raw[5]) || !bcd_digit(raw[6])) {
        return HAL_ERROR;
    }
    time->seconds = from_bcd(raw[0] & (uint8_t)~DS1307_CLOCK_HALT);
    time->minutes = from_bcd(raw[1]);
    time->hours = hours_from_reg(raw[2]);
    time->weekday = from_bcd(raw[3]);
    time->day = from_bcd(raw[4]);
    time->month = from_bcd(raw[5]);
    time->year = from_bcd(raw[6]);
    if (!time_valid(time)) {
        return HAL_ERROR;
    }
    return HAL_OK;
}

static HAL_StatusTypeDef read_reg(const DS1307 *rtc, uint8_t reg, uint8_t *data, uint16_t size)
{
    if (!ready(rtc) || data == NULL || size == 0U) {
        return HAL_ERROR;
    }
    return HAL_I2C_Mem_Read(rtc->i2c, (uint16_t)(rtc->address << 1), reg,
                            I2C_MEMADD_SIZE_8BIT, data, size, DS1307_TIMEOUT_MS);
}

static HAL_StatusTypeDef write_reg(const DS1307 *rtc, uint8_t reg, uint8_t *data, uint16_t size)
{
    if (!ready(rtc) || data == NULL || size == 0U) {
        return HAL_ERROR;
    }
    return HAL_I2C_Mem_Write(rtc->i2c, (uint16_t)(rtc->address << 1), reg,
                             I2C_MEMADD_SIZE_8BIT, data, size, DS1307_TIMEOUT_MS);
}

HAL_StatusTypeDef DS1307_Init(DS1307 *rtc, I2C_HandleTypeDef *i2c, uint8_t address)
{
    if (rtc == NULL) {
        return HAL_ERROR;
    }
    rtc->i2c = NULL;
    if (i2c == NULL || address < 0x08U || address > 0x77U) {
        return HAL_ERROR;
    }
    rtc->i2c = i2c;
    rtc->address = address;
    return HAL_OK;
}

HAL_StatusTypeDef DS1307_GetTime(const DS1307 *rtc, DS1307_Time *time)
{
    uint8_t raw[DS1307_TIME_SIZE];
    if (time == NULL) {
        return HAL_ERROR;
    }
    HAL_StatusTypeDef status = read_reg(rtc, DS1307_REG_SECONDS, raw, sizeof(raw));
    if (status != HAL_OK) {
        return status;
    }
    return decode_time(raw, time);
}

HAL_StatusTypeDef DS1307_SetTime(const DS1307 *rtc, const DS1307_Time *time)
{
    if (!time_valid(time)) {
        return HAL_ERROR;
    }
    uint8_t raw[DS1307_TIME_SIZE] = {
        to_bcd(time->seconds), to_bcd(time->minutes), to_bcd(time->hours),
        to_bcd(time->weekday), to_bcd(time->day), to_bcd(time->month), to_bcd(time->year)
    };
    return write_reg(rtc, DS1307_REG_SECONDS, raw, sizeof(raw));
}

const char *DS1307_WeekdayName(uint8_t weekday)
{
    static const char *const names[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    if (weekday < 1U || weekday > 7U) {
        return NULL;
    }
    return names[weekday - 1U];
}

HAL_StatusTypeDef DS1307_OscillatorStopped(const DS1307 *rtc, bool *stopped)
{
    uint8_t seconds = 0;
    if (stopped == NULL) {
        return HAL_ERROR;
    }
    HAL_StatusTypeDef status = read_reg(rtc, DS1307_REG_SECONDS, &seconds, 1);
    if (status != HAL_OK) {
        return status;
    }
    *stopped = (seconds & DS1307_CLOCK_HALT) != 0;
    return HAL_OK;
}

static HAL_StatusTypeDef set_clock_halt(const DS1307 *rtc, bool halted)
{
    uint8_t seconds = 0;
    HAL_StatusTypeDef status = read_reg(rtc, DS1307_REG_SECONDS, &seconds, 1);
    if (status != HAL_OK) {
        return status;
    }
    seconds = halted ? (uint8_t)(seconds | DS1307_CLOCK_HALT)
                     : (uint8_t)(seconds & (uint8_t)~DS1307_CLOCK_HALT);
    return write_reg(rtc, DS1307_REG_SECONDS, &seconds, 1);
}

HAL_StatusTypeDef DS1307_Start(const DS1307 *rtc)
{
    return set_clock_halt(rtc, false);
}

HAL_StatusTypeDef DS1307_Halt(const DS1307 *rtc)
{
    return set_clock_halt(rtc, true);
}

static void corrupt_register(uint8_t *raw)
{
    raw[1] = 0x0A;
}

static void report_date(FILE *out, DS1307_Time time, const char *label)
{
    const char *verdict = time_valid(&time) ? "принята" : "отклонена";
    fprintf(out, "%s %s\r\n", label, verdict);
}

HAL_StatusTypeDef DS1307_RunDemo(DS1307 *rtc, GPIO_TypeDef *sqw_port, uint16_t sqw_pin, FILE *out)
{
    uint8_t raw[DS1307_TIME_SIZE];
    DS1307_Time time = {0};
    if (!ready(rtc) || sqw_port == NULL || out == NULL) {
        return HAL_ERROR;
    }
    report_date(out, (DS1307_Time){.hours = 12, .weekday = 1, .day = 31, .month = 4, .year = 26},
                "31.04");
    report_date(out, (DS1307_Time){.hours = 12, .weekday = 1, .day = 29, .month = 2, .year = 99},
                "29.02.99");
    report_date(out, (DS1307_Time){.hours = 12, .weekday = 1, .day = 29, .month = 2, .year = 0},
                "29.02.00");

    HAL_StatusTypeDef status = read_reg(rtc, DS1307_REG_SECONDS, raw, sizeof(raw));
    if (status == HAL_OK) {
        corrupt_register(raw);
        fprintf(out, "мусор в регистре %s\r\n",
                decode_time(raw, &time) == HAL_ERROR ? "отклонён" : "пропущен");
        status = DS1307_GetTime(rtc, &time);
    }
    if (status == HAL_OK) {
        fprintf(out, "%s %02u.%02u.%02u %02u:%02u:%02u\r\n", DS1307_WeekdayName(time.weekday),
                time.day, time.month, time.year, time.hours, time.minutes, time.seconds);
    }
    if (status == HAL_OK) {
        status = DS1307_SetSquareWave(rtc, DS1307_SQW_1HZ);
    }
    if (status == HAL_OK) {
        uint32_t edges = DS1307_CountEdges(sqw_port, sqw_pin, 1000);
        fprintf(out, "SQW 1 Гц: %lu фронт за секунду\r\n", (unsigned long)edges);
    }
    return status;
}

static bool ram_fits(uint8_t offset, uint8_t length)
{
    return length > 0U && (uint16_t)offset + length <= DS1307_RAM_SIZE;
}

HAL_StatusTypeDef DS1307_ReadRam(const DS1307 *rtc, uint8_t offset, uint8_t *data, uint8_t length)
{
    if (!ram_fits(offset, length)) {
        return HAL_ERROR;
    }
    return read_reg(rtc, (uint8_t)(DS1307_REG_RAM + offset), data, length);
}

HAL_StatusTypeDef DS1307_WriteRam(const DS1307 *rtc, uint8_t offset, const uint8_t *data,
                                  uint8_t length)
{
    if (!ram_fits(offset, length)) {
        return HAL_ERROR;
    }
    return write_reg(rtc, (uint8_t)(DS1307_REG_RAM + offset), (uint8_t *)data, length);
}

HAL_StatusTypeDef DS1307_SetSquareWave(const DS1307 *rtc, DS1307_Rate rate)
{
    uint8_t control = 0;
    switch (rate) {
    case DS1307_SQW_OFF:
        break;
    case DS1307_SQW_1HZ:
        control = DS1307_SQWE;
        break;
    case DS1307_SQW_4096HZ:
        control = DS1307_SQWE | 0x01U;
        break;
    case DS1307_SQW_8192HZ:
        control = DS1307_SQWE | 0x02U;
        break;
    case DS1307_SQW_32768HZ:
        control = DS1307_SQWE | 0x03U;
        break;
    default:
        return HAL_ERROR;
    }
    return write_reg(rtc, DS1307_REG_CONTROL, &control, 1);
}

uint32_t DS1307_CountEdges(GPIO_TypeDef *port, uint16_t pin, uint32_t window_ms)
{
    uint32_t edges = 0;
    uint32_t start = HAL_GetTick();
    GPIO_PinState previous = HAL_GPIO_ReadPin(port, pin);
    while (HAL_GetTick() - start < window_ms) {
        GPIO_PinState level = HAL_GPIO_ReadPin(port, pin);
        if (previous == GPIO_PIN_RESET && level == GPIO_PIN_SET) {
            edges++;
        }
        previous = level;
    }
    return edges;
}
