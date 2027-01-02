#ifndef I2C_TOOLS_H
#define I2C_TOOLS_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Набор диагностических инструментов для шины I2C на STM32 (аналог
    утилит i2c-tools из Linux - i2cdetect/i2cget/i2cset/i2cdump и т.п.,
    но как функции прямо в прошивке). Из исходного списка утилит
    сознательно не реализованы: пассивный сниффер и логический
    анализатор (нужно отдельное оборудование/ПО на компьютере),
    графический конструктор I2C-дерева и специализированные
    программаторы EEPROM под USB-адаптеры (это host-side инструменты,
    не относятся к прошивке контроллера).

    КАК ПОЛЬЗОВАТЬСЯ

    1. CubeMX
       I2Cx уже должен быть настроен и инициализирован обычным образом
       (как для mpu6050.h и любого другого I2C-устройства).
       Для восстановления шины (i2cToolsRecoverBus) нужно знать выводы
       SCL/SDA, назначенные этому I2C в CubeMX (посмотреть в Pinout).

    2. Файлы
       i2c_tools.h в Core/Inc, i2c_tools.c в Core/Src.
       Для CMake добавить Core/Src/i2c_tools.c в target_sources().

    3. Инициализация
       I2cTools tools;
       i2cToolsInit(&tools, &hi2c1, SCL_GPIO_Port, SCL_Pin,
                                    SDA_GPIO_Port, SDA_Pin);

    4. Сканер шины (аналог i2cdetect) - какие устройства отвечают
       uint8_t found[16];
       uint8_t count = i2cToolsScan(&tools, found, 16);
       for (uint8_t i = 0; i < count; i++) {
           ... found[i] - 7-битный адрес устройства (0x03..0x77) ...
       }

    5. Чтение/запись одного регистра (аналог i2cget/i2cset)
       uint8_t value;
       i2cToolsReadReg(&tools, 0x68, 0x75, &value);  адрес, регистр, куда
       i2cToolsWriteReg(&tools, 0x68, 0x6B, 0x00);    адрес, регистр, значение

    6. Дамп нескольких регистров подряд (аналог i2cdump)
       uint8_t dump[16];
       i2cToolsDump(&tools, 0x68, 0x3B, dump, sizeof(dump));
                            адрес, с какого регистра, куда, сколько байт

    7. Восстановление "зависшей" шины
       Если устройство удерживает SDA низким (обрыв посреди транзакции,
       сброс питания не в момент STOP и т.п.) - шина блокируется намертво.
       i2cToolsRecoverBus(&tools);
       Выдаёт до 9 тактов на SCL, формирует STOP и переинициализирует
       периферию I2C. Вызывать, когда обмен с устройством перестал
       проходить без видимой причины (HAL возвращает HAL_BUSY/HAL_ERROR
       постоянно).

    8. EEPROM 24Cxx-совместимые микросхемы
       use16BitAddr: false для малых (24C01..24C16, адрес регистра - 1
       байт), true для больших (24C32 и старше - адрес 2 байта).
       uint8_t buf[16];
       i2cToolsEepromRead(&tools, 0x50, 0, false, buf, sizeof(buf));
       i2cToolsEepromWrite(&tools, 0x50, 0, false, buf, sizeof(buf));

       ВАЖНО: размер страницы записи (обычно 8-64 байта, зависит от
       конкретной микросхемы) лучше не превышать за один вызов
       i2cToolsEepromWrite() - запись, выходящая за границу страницы,
       у многих EEPROM зацикливается внутри той же страницы вместо
       перехода на следующую, и часть данных будет потеряна. Проверьте
       размер страницы в документации на вашу микросхему.

    9. Мультиплексор TCA9548A/PCA9546 - выбор канала(ов)
       channelMask - бит N включает канал N (0x01 - канал 0, 0x04 -
       канал 2, 0x00 - все каналы выключены). Обычно используют только
       один бит за раз, чтобы не было конфликта адресов между каналами.
       i2cToolsMuxSelect(&tools, 0x70, 0x01); включить канал 0

    10. Простой стресс-тест линии
        Повторно читает один регистр count раз, считает число неудач -
        помогает выявить нестабильность шины (наводки, слишком длинные
        провода, неверный номинал подтяжки) под нагрузкой.
        uint16_t failures = i2cToolsStressTest(&tools, 0x68, 0x75, 1000);

    11. Если не работает
        Сканер не находит ничего: проверить подтягивающие резисторы
        (обычно 4.7 кОм на SDA и SCL к VCC), питание устройств, что
        I2C в CubeMX реально инициализирован.
        Шина виснет периодически: добавьте i2cToolsRecoverBus() в
        обработку ошибок ваших операций с датчиками (по таймауту или
        коду ошибки HAL) перед повторной попыткой.
*/

#include <stdbool.h>
#include <stdint.h>

#include "stm32_family.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    I2C_HandleTypeDef *i2c;
    GPIO_TypeDef *sclPort;
    uint16_t sclPin;
    GPIO_TypeDef *sdaPort;
    uint16_t sdaPin;
} I2cTools;

void i2cToolsInit(I2cTools *tools, I2C_HandleTypeDef *i2c,
                  GPIO_TypeDef *sclPort, uint16_t sclPin,
                  GPIO_TypeDef *sdaPort, uint16_t sdaPin);

/* Сканирование адресов 0x03..0x77 (как i2cdetect по умолчанию -
   адреса вне этого диапазона зарезервированы протоколом). Найденные
   адреса записываются в found, не больше maxCount. Возвращает,
   сколько реально найдено. */
uint8_t i2cToolsScan(I2cTools *tools, uint8_t *found, uint8_t maxCount);

/* Чтение/запись одного регистра устройства (address - 7-битный) */
HAL_StatusTypeDef i2cToolsReadReg(I2cTools *tools, uint8_t address,
                                  uint8_t reg, uint8_t *value);
HAL_StatusTypeDef i2cToolsWriteReg(I2cTools *tools, uint8_t address,
                                   uint8_t reg, uint8_t value);

/* Дамп count регистров подряд, начиная со startReg */
HAL_StatusTypeDef i2cToolsDump(I2cTools *tools, uint8_t address,
                               uint8_t startReg, uint8_t *buf, uint16_t count);

/* Восстановление "зависшей" шины (SDA удерживается низким каким-то
   устройством) - см. пункт 7 выше. Временно использует выводы SCL/SDA
   как обычные GPIO, затем возвращает их в режим I2C и переинициализирует
   периферию. */
void i2cToolsRecoverBus(I2cTools *tools);

/* EEPROM 24Cxx - см. пункт 8 выше про размер страницы */
HAL_StatusTypeDef i2cToolsEepromRead(I2cTools *tools, uint8_t address,
                                     uint16_t memAddr, bool use16BitAddr,
                                     uint8_t *buf, uint16_t len);
HAL_StatusTypeDef i2cToolsEepromWrite(I2cTools *tools, uint8_t address,
                                      uint16_t memAddr, bool use16BitAddr,
                                      const uint8_t *data, uint16_t len);

/* Мультиплексор TCA9548A/PCA9546 - см. пункт 9 выше */
HAL_StatusTypeDef i2cToolsMuxSelect(I2cTools *tools, uint8_t muxAddress,
                                    uint8_t channelMask);

/* Стресс-тест: count повторных чтений одного регистра, возвращает
   число неудачных попыток (0 - всё стабильно) */
uint16_t i2cToolsStressTest(I2cTools *tools, uint8_t address, uint8_t reg,
                            uint16_t count);

#ifdef __cplusplus
}
#endif

#endif /* I2C_TOOLS_H */
