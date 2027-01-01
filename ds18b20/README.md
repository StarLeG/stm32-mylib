# DS18B20

Библиотека для цифровых термометров DS18B20 на шине 1-Wire. На одной линии может сидеть
несколько датчиков: библиотека находит их ROM-коды и адресует каждый отдельно.

Протокол критичен к микросекундным интервалам, поэтому нужен свободный таймер с шагом 1 мкс —
тот же, что и для [DHT](../Sensor%20DHT/README.md). Библиотеки таймер не занимают монопольно,
одним таймером могут пользоваться обе.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/ds18b20.h` | Публичный API |
| `Src/ds18b20.c` | Реализация |
| `Example/ds18b20_example.c` | Опрос нескольких датчиков на одной линии |

Заголовок подключает `main.h` из проекта CubeMX.

## Подключение

Вывод DQ — на любой GPIO, между DQ и VCC подтягивающий резистор 4,7 кОм (на готовых модулях
он часто уже стоит).

Библиотека рассчитана на обычное питание тремя проводами: VDD, GND и DQ. Паразитное питание
(только DQ и GND) требует сильной подтяжки на время преобразования, а её здесь нет,
так что при таком подключении датчики работают ненадёжно.

### Таймер

Свободный таймер, считающий с шагом ровно 1 мкс, без прерываний:

- Clock Source: Internal Clock
- Prescaler: частота шины таймера в МГц минус 1 (99 при 100 МГц)
- Counter Period (ARR): максимум

После `MX_TIMx_Init()`:

```c
HAL_TIM_Base_Start(&htim2);
```

### Вывод DQ

В CubeMX выводу назначается любая функция GPIO, например `GPIO_Output`, — только ради
тактирования порта. Направление вывода библиотека переключает сама, напрямую через регистры
GPIO: на шине 1-Wire переключений слишком много, чтобы каждый раз делать это через `HAL_GPIO_Init()`.

## API

```c
void ds18b20Init(Ds18b20Bus *bus, TIM_HandleTypeDef *timer,
                 GPIO_TypeDef *port, uint16_t pin);

uint8_t ds18b20Search(Ds18b20Bus *bus, uint8_t romCodes[][8], uint8_t maxCount);

DsStatus ds18b20StartConvert(Ds18b20Bus *bus, const uint8_t rom[8]);
DsStatus ds18b20ReadTemperature(Ds18b20Bus *bus, const uint8_t rom[8], float *temperature);
DsStatus ds18b20ReadOne(Ds18b20Bus *bus, float *temperature);

DsStatus ds18b20SetResolution(Ds18b20Bus *bus, const uint8_t rom[8], uint8_t bits);
uint16_t ds18b20ConversionTimeMs(uint8_t bits);
```

Коды возврата: `DS_OK`, `DS_NO_DEVICE` (нет отклика на сброс линии), `DS_CRC_ERROR`
(контрольная сумма не сошлась), `DS_INVALID_PARAM` (например, разрешение вне 9..12 бит).

`rom == NULL` в функциях означает «все датчики на линии сразу». Для чтения температуры
это работает, только когда датчик на линии ровно один.

## Разрешение

| Бит | Шаг | Время преобразования |
|---|---|---|
| 9 | 0,5 °C | 93,75 мс |
| 10 | 0,25 °C | 187,5 мс |
| 11 | 0,125 °C | 375 мс |
| 12 | 0,0625 °C | 750 мс |

По умолчанию датчики работают с 12 битами. Задаётся разрешение через `ds18b20SetResolution()`,
а ждать после запуска преобразования нужно `ds18b20ConversionTimeMs()` миллисекунд.

## Пример: один датчик

`ds18b20ReadOne()` делает всё сам: запускает преобразование, ждёт и читает результат.
Вызов блокирующий, около 750 мс при 12 битах, так что чаще раза в секунду смысла нет.

```c
#include "ds18b20.h"

static Ds18b20Bus bus;

void dsSetup(void)   /* после MX_GPIO_Init() и MX_TIM2_Init() */
{
    HAL_TIM_Base_Start(&htim2);
    ds18b20Init(&bus, &htim2, DS_GPIO_Port, DS_Pin);
}

void dsPoll(void)
{
    float temperature;
    if (ds18b20ReadOne(&bus, &temperature) == DS_OK) {
        /* temperature, °C */
    }
}
```

## Пример: несколько датчиков

Поиск ROM-кодов делается один раз при старте, а не в каждом цикле. Преобразование
запускается у всех датчиков разом — они считают параллельно, и ждать нужно только один раз.

```c
uint8_t sensors[8][8];   /* ROM-коды, по 8 байт */
uint8_t count;
float temperatures[8];

void dsSetup(void)
{
    HAL_TIM_Base_Start(&htim2);
    ds18b20Init(&bus, &htim2, DS_GPIO_Port, DS_Pin);
    count = ds18b20Search(&bus, sensors, 8);
}

void dsPoll(void)   /* не чаще раза в секунду */
{
    if (count == 0U) {
        return;
    }

    ds18b20StartConvert(&bus, NULL);            /* NULL — все датчики на линии */
    HAL_Delay(ds18b20ConversionTimeMs(12));

    for (uint8_t i = 0; i < count; i++) {
        float temperature;
        if (ds18b20ReadTemperature(&bus, sensors[i], &temperature) == DS_OK) {
            temperatures[i] = temperature;
        }
    }
}
```

Полный пример — в `Example/ds18b20_example.c`.

## Если не работает

- `DS_NO_DEVICE` — нет отклика на сброс линии. Проверьте подключение, подтягивающий резистор
  и что таймер запущен и считает с шагом 1 мкс.
- `DS_CRC_ERROR` — связь есть, но данные битые: помехи, длинный провод без экрана,
  слишком много датчиков на линии без повторителя.
- `ds18b20Search()` находит не всех — увеличьте `maxCount` или на линии сидит постороннее
  устройство 1-Wire.
