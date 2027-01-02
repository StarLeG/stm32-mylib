# I2C Tools

Набор диагностики шины I2C для STM32 (HAL). Это функции прямо в прошивке,
аналог утилит `i2cdetect`, `i2cget`, `i2cset` и `i2cdump` из Linux: сканер
адресов, чтение и запись регистров, дамп, восстановление зависшей шины, доступ к
EEPROM серии 24Cxx, переключение каналов мультиплексора TCA9548A и стресс-тест
линии.

Пассивный сниффер, логический анализатор и программаторы EEPROM под USB-адаптеры
здесь не реализованы: это инструменты на стороне компьютера, а не прошивки.

Все операции блокирующие, с таймаутом до 200 мс, а восстановление шины ещё и
переключает выводы в режим GPIO. Вызывайте из главного цикла, а не из прерывания.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/i2c_tools.h` | Публичный API |
| `Src/i2c_tools.c` | Реализация |
| `Example/i2c_tools_example.c` | Сканер при старте и восстановление шины при сбое |

Положите заголовок в `Core/Inc`, исходник в `Core/Src` и добавьте его в сборку
(`target_sources()` в CMake или в проект STM32CubeIDE). Проще подключить библиотеку
целиком через её `CMakeLists.txt` — как это сделать, написано в
[корневом README](../README.md).

## Подключение

Отдельного железа библиотека не требует: она работает с тем I2C, который уже
настроен в проекте для датчиков. В `i2cToolsInit()` кроме хэндла передаются
выводы SCL и SDA — они нужны только восстановлению шины, которое на время
переключает их в обычный GPIO. Номера выводов смотрите в Pinout view CubeMX.

Подтягивающие резисторы на SDA и SCL к питанию обязательны, обычно 4,7 кОм. Без
них сканер не найдёт ни одного устройства, даже если всё остальное подключено
правильно.

## API

```c
void i2cToolsInit(I2cTools *tools, I2C_HandleTypeDef *i2c,
                  GPIO_TypeDef *sclPort, uint16_t sclPin,
                  GPIO_TypeDef *sdaPort, uint16_t sdaPin);

uint8_t i2cToolsScan(I2cTools *tools, uint8_t *found, uint8_t maxCount);

HAL_StatusTypeDef i2cToolsReadReg(I2cTools *tools, uint8_t address,
                                  uint8_t reg, uint8_t *value);
HAL_StatusTypeDef i2cToolsWriteReg(I2cTools *tools, uint8_t address,
                                   uint8_t reg, uint8_t value);
HAL_StatusTypeDef i2cToolsDump(I2cTools *tools, uint8_t address,
                               uint8_t startReg, uint8_t *buf, uint16_t count);

void i2cToolsRecoverBus(I2cTools *tools);

HAL_StatusTypeDef i2cToolsEepromRead(I2cTools *tools, uint8_t address,
                                     uint16_t memAddr, bool use16BitAddr,
                                     uint8_t *buf, uint16_t len);
HAL_StatusTypeDef i2cToolsEepromWrite(I2cTools *tools, uint8_t address,
                                      uint16_t memAddr, bool use16BitAddr,
                                      const uint8_t *data, uint16_t len);

HAL_StatusTypeDef i2cToolsMuxSelect(I2cTools *tools, uint8_t muxAddress,
                                    uint8_t channelMask);

uint16_t i2cToolsStressTest(I2cTools *tools, uint8_t address, uint8_t reg,
                            uint16_t count);
```

Все адреса — 7-битные, без сдвига. Библиотека сдвигает их сама, когда передаёт в
HAL.

`i2cToolsScan()` опрашивает адреса от `0x03` до `0x77`, как `i2cdetect` по
умолчанию: адреса за пределами этого диапазона зарезервированы протоколом.
Найденные записываются в `found`, но не больше `maxCount`. Возвращает, сколько
устройств нашлось.

`i2cToolsReadReg()` и `i2cToolsWriteReg()` работают с одним 8-битным регистром.
`i2cToolsDump()` читает `count` регистров подряд, начиная со `startReg`.

`i2cToolsRecoverBus()` нужен, когда устройство оборвало транзакцию на середине и
держит SDA в нуле: шина после этого мертва, и HAL постоянно возвращает `HAL_BUSY`
или `HAL_ERROR`. Функция выдаёт до 9 тактов на SCL, пока линия не отпустится,
формирует STOP вручную и заново инициализирует периферию I2C. Регистр выбора
альтернативной функции выводов она не трогает — меняется только режим пина, и в
конце он возвращается обратно.

`i2cToolsEepromRead()` и `i2cToolsEepromWrite()` работают с EEPROM серии 24Cxx.
`use16BitAddr` равен `false` для малых микросхем 24C01..24C16, где адрес ячейки
занимает один байт, и `true` для 24C32 и старше, где два. После записи библиотека
ждёт 5 мс, пока микросхема завершит внутренний цикл. За один вызов записи не
выходите за размер страницы, обычно 8–64 байта: у многих EEPROM запись, пересёкшая
границу страницы, зацикливается внутри неё, и хвост данных затирает начало. Размер
страницы смотрите в документации на микросхему.

`i2cToolsMuxSelect()` переключает каналы мультиплексора TCA9548A или PCA9546.
`channelMask` — битовая маска: бит N включает канал N, `0x01` это канал 0, `0x04`
канал 2, `0x00` гасит все. Обычно включают один канал за раз, иначе устройства с
одинаковыми адресами на разных каналах окажутся на шине одновременно.

`i2cToolsStressTest()` читает один регистр `count` раз и возвращает число неудач.
Ноль значит, что линия стабильна. Ненулевое значение под нагрузкой указывает на
наводки, слишком длинные провода или неверный номинал подтяжки.

## Пример

Сканер при старте и повторная попытка чтения после восстановления шины. Вызывать
`i2cDiagSetup()` после `MX_I2C1_Init()`.

```c
#include "i2c_tools.h"

extern I2C_HandleTypeDef hi2c1;
static I2cTools tools;

void i2cDiagSetup(void)
{
    uint8_t found[16];

    i2cToolsInit(&tools, &hi2c1, SCL_GPIO_Port, SCL_Pin,
                                 SDA_GPIO_Port, SDA_Pin);

    uint8_t count = i2cToolsScan(&tools, found, 16);
    /* found[0..count-1] — 7-битные адреса устройств на шине */
    (void)count;
}
```

Полный пример, включая повтор чтения MPU-6050 после `i2cToolsRecoverBus()`, —
в `Example/i2c_tools_example.c`.

## Если не работает

- Сканер не находит ничего — нет подтягивающих резисторов на SDA и SCL, устройства
  не запитаны или I2C не инициализирован до вызова `i2cToolsScan()`.
- Шина периодически виснет — вызывайте `i2cToolsRecoverBus()` в обработке ошибки
  обмена, до повторной попытки. Без этого устройство так и будет держать SDA.
- Запись в EEPROM теряет часть данных — за один вызов `i2cToolsEepromWrite()`
  передано больше байт, чем вмещает страница микросхемы.
- После переключения мультиплексора устройства не видны — в маске включено
  несколько каналов сразу, и на шине оказались два устройства с одним адресом.
