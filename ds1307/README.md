# DS1307

Библиотека для часов реального времени DS1307 по I2C: чтение и запись времени и даты,
56 байт RAM чипа и генератор прямоугольных импульсов SQW.

Часы всегда ведутся в 24-часовом формате, год хранится двумя цифрами (0..99).
Библиотека сама переводит значения в BCD и обратно, а перед записью проверяет дату:
дни месяца и високосный февраль. Невозможная дата и битый BCD при чтении возвращают
`HAL_ERROR`, буфер при этом не меняется.

## Файлы

| Файл | Назначение |
|---|---|
| `ds1307.h` | Публичный API |
| `ds1307.c` | Реализация |

Оба файла кладутся в проект, `.c` добавляется в сборку.

Заголовок подключает `stm32f1xx_hal.h`. Для другой серии замените эту строку
на заголовок HAL своего контроллера — остальной код от серии не зависит.

## Подключение

DS1307 сидит на I2C по адресу `0x68`. Вывод VBAT обязательно посадите на батарейку:
без неё время сбрасывается при каждом выключении питания, и чип поднимает бит CH
(clock halt) — признак того, что генератор останавливался.

В STM32CubeMX включите I2C, выводы SCL и SDA — альтернативная функция I2C с подтяжкой.
Внешние подтягивающие резисторы на линии всё равно нужны.

## API

```c
HAL_StatusTypeDef DS1307_Init(DS1307 *rtc, I2C_HandleTypeDef *i2c, uint8_t address);
HAL_StatusTypeDef DS1307_GetTime(const DS1307 *rtc, DS1307_Time *time);
HAL_StatusTypeDef DS1307_SetTime(const DS1307 *rtc, const DS1307_Time *time);
const char *DS1307_WeekdayName(uint8_t weekday);   /* 1..7 -> "Mon".."Sun", иначе NULL */

HAL_StatusTypeDef DS1307_OscillatorStopped(const DS1307 *rtc, bool *stopped);
HAL_StatusTypeDef DS1307_Start(const DS1307 *rtc);   /* снять бит CH, генератор идёт */
HAL_StatusTypeDef DS1307_Halt(const DS1307 *rtc);    /* поднять бит CH, генератор стоит */

HAL_StatusTypeDef DS1307_ReadRam(const DS1307 *rtc, uint8_t offset, uint8_t *data, uint8_t length);
HAL_StatusTypeDef DS1307_WriteRam(const DS1307 *rtc, uint8_t offset, const uint8_t *data, uint8_t length);

HAL_StatusTypeDef DS1307_SetSquareWave(const DS1307 *rtc, DS1307_Rate rate);
uint32_t DS1307_CountEdges(GPIO_TypeDef *port, uint16_t pin, uint32_t window_ms);
```

Адрес в `DS1307_Init()` — семибитный, без сдвига, для DS1307 это `0x68`.
Допустимы адреса от `0x08` до `0x77`, всё остальное функция отклоняет.

Время передаётся структурой:

```c
typedef struct {
    uint8_t seconds;   /* 0..59 */
    uint8_t minutes;   /* 0..59 */
    uint8_t hours;     /* 0..23 */
    uint8_t weekday;   /* 1..7, 1 — понедельник */
    uint8_t day;       /* 1..31 */
    uint8_t month;     /* 1..12 */
    uint8_t year;      /* 0..99 */
} DS1307_Time;
```

Бит CH на возвращаемые секунды не влияет: `DS1307_GetTime()` его маскирует.
Остановку генератора проверяйте отдельно через `DS1307_OscillatorStopped()`.

RAM чипа — 56 байт, регистры `0x08..0x3F`. Смещение и длина за этими пределами
отклоняются. Смещение отсчитывается от начала RAM, а не от нулевого регистра.

Частоты генератора SQW: `DS1307_SQW_OFF`, `DS1307_SQW_1HZ`, `DS1307_SQW_4096HZ`,
`DS1307_SQW_8192HZ`, `DS1307_SQW_32768HZ`. `DS1307_SQW_OFF` гасит выход и оставляет его низким.

`DS1307_CountEdges()` считает нарастающие фронты на выводе за окно `window_ms` миллисекунд.
Вывод должен быть уже настроен входом — функция его не трогает. Вызов блокирующий:
на всё окно процессор занят опросом.

## Пример

```c
#include "ds1307.h"

DS1307 rtc;

/* после MX_I2C1_Init() */
DS1307_Init(&rtc, &hi2c1, 0x68);

/* выставить время один раз, например по кнопке */
DS1307_Time set = { 0, 30, 12, 4, 1, 1, 26 };   /* 12:30:00, четверг, 01.01.2026 */
DS1307_SetTime(&rtc, &set);
DS1307_Start(&rtc);

/* в цикле while (1) */
DS1307_Time now;
if (DS1307_GetTime(&rtc, &now) == HAL_OK) {
    const char *day = DS1307_WeekdayName(now.weekday);   /* "Thu" */
}

bool stopped = false;
if (DS1307_OscillatorStopped(&rtc, &stopped) == HAL_OK && stopped) {
    /* генератор стоял: пропало питание VBAT, время недостоверно */
}
```

Запись и чтение RAM:

```c
uint8_t note[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
DS1307_WriteRam(&rtc, 0, note, sizeof(note));

uint8_t back[4];
DS1307_ReadRam(&rtc, 0, back, sizeof(back));
```

Меандр 1 Гц на выводе SQW и проверка, что он реально идёт:

```c
DS1307_SetSquareWave(&rtc, DS1307_SQW_1HZ);

/* SQW_GPIO_Port / SQW_Pin — вход, к которому подведён вывод SQW */
uint32_t edges = DS1307_CountEdges(SQW_GPIO_Port, SQW_Pin, 1000);
/* при исправном генераторе за секунду насчитается около 1 фронта */
```

## Если не работает

- `DS1307_GetTime()` возвращает `HAL_ERROR` сразу после включения — генератор стоял,
  в регистрах мусор. Выставьте время через `DS1307_SetTime()` и запустите `DS1307_Start()`.
- Чип не отвечает на шине — проверьте подтяжки SCL/SDA и адрес `0x68`.
- Время сбрасывается после выключения — нет батарейки на VBAT.
