#ifndef RC522_H
#define RC522_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для RFID-модуля RC522 (STM32F4, HAL, SPI).
    Карты ISO 14443A: чтение UID (4/7/10 байт),
    чтение и запись блоков MIFARE Classic.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение (питание модуля только 3,3 В)
       SCK  - PA5      SDA(CS) - PA4
       MISO - PA6      RST     - PB0
       MOSI - PA7      IRQ     - не подключать

    2. CubeMX
       SPI1: Full-Duplex Master, 8 бит, MSB First, CPOL Low, CPHA 1 Edge,
             NSS Software, частота не выше 10 МБит/с.
       PA4 и PB0: GPIO_Output, начальный уровень High.

    3. Файлы
       rc522.h в Core/Inc, rc522.c в Core/Src.
       Для CMake добавить Core/Src/rc522.c в target_sources().

    4. Использование
       Rc522 rfid;
       rc522Init(&rfid, &hspi1);          после MX_SPI1_Init()

       Rc522Uid uid;
       if (rc522ReadCard(&rfid, &uid) == RC522_OK) {
           ... uid.bytes, uid.size ...
           rc522Halt(&rfid);              завершить работу с картой
       }

    5. Блоки MIFARE Classic (по 16 байт)
       rc522Auth() -> rc522ReadBlock() / rc522WriteBlock() -> rc522Halt().
       Заводской ключ новых карт: FF FF FF FF FF FF.
       Запись в блок 0 и в блоки ключей (3, 7, 11, ...) запрещена
       библиотекой, чтобы случайно не заблокировать сектор.

    6. Копирование ключа домофона (UID)
       Работает только на "магических" картах с открытым UID
       (ищутся как "UID changeable card", "CUID", "Gen1a").
       Обычная карта или заводской брелок UID поменять не дают.

       Rc522Uid source;
       rc522ReadCard(&rfid, &source);     считать UID оригинального ключа

       ... поднести вместо него чистую магическую карту ...

       rc522WriteUid(&rfid, source.bytes, 0x08);  0x08 - тип Mifare 1K

    7. Ограничения
       Подносить по одной карте. Функции блокирующие,
       из прерываний не вызывать.
       Домофонные ключи на 125 кГц (Em-Marine) этот модуль не читает,
       нужен отдельный приемник этого диапазона.

    8. Если не работает
       rc522GetVersion() должна вернуть обычно 0x91 или 0x92
       (у клонов бывает другое). 0x00 или 0xFF: проверить провода и SPI.
       rc522WriteUid() вернула RC522_DENIED: карта не магическая,
       на нее UID записать нельзя.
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

/* ---------- Выводы по умолчанию ---------- */
#ifndef RC522_CS_PIN
#define RC522_CS_PIN    GPIO_PIN_4
#define RC522_CS_PORT   GPIOA
#endif
#ifndef RC522_RST_PIN
#define RC522_RST_PIN   GPIO_PIN_0
#define RC522_RST_PORT  GPIOB
#endif

#define RC522_BLOCK_SIZE  16U
#define RC522_KEY_SIZE    6U

/* Результат выполнения */
typedef enum {
    RC522_OK = 0,
    RC522_NO_CARD,      /* карты нет или она не отвечает */
    RC522_ERROR,        /* ошибка обмена, CRC или коллизия */
    RC522_AUTH_FAILED,  /* не подошел ключ */
    RC522_DENIED        /* запрещенная операция или отказ карты */
} Rc522Status;

/* Тип ключа MIFARE Classic */
typedef enum {
    RC522_KEY_A = 0x60,
    RC522_KEY_B = 0x61
} Rc522KeyType;

/* Идентификатор карты */
typedef struct {
    uint8_t bytes[10];
    uint8_t size;       /* 4, 7 или 10 */
    uint8_t sak;        /* код типа карты */
} Rc522Uid;

/* Описание модуля */
typedef struct {
    SPI_HandleTypeDef *spi;
} Rc522;

/* Сброс и настройка модуля. RC522_ERROR, если модуль не отвечает. */
Rc522Status rc522Init(Rc522 *self, SPI_HandleTypeDef *spi);

/* Версия микросхемы */
uint8_t rc522GetVersion(Rc522 *self);

/* Найти новую карту и прочитать ее UID */
Rc522Status rc522ReadCard(Rc522 *self, Rc522Uid *uid);

/* Авторизация сектора, в котором находится блок */
Rc522Status rc522Auth(Rc522 *self, Rc522KeyType type, uint8_t block,
                      const uint8_t key[RC522_KEY_SIZE], const Rc522Uid *uid);

/* Прочитать блок после авторизации */
Rc522Status rc522ReadBlock(Rc522 *self, uint8_t block,
                           uint8_t data[RC522_BLOCK_SIZE]);

/* Записать блок после авторизации */
Rc522Status rc522WriteBlock(Rc522 *self, uint8_t block,
                            const uint8_t data[RC522_BLOCK_SIZE]);

/*
    Записать новый UID (4 байта) в блок 0.
    Работает только с "магическими" картами с открытым UID,
    авторизация не нужна. sak - код типа карты (0x08 для Mifare 1K).
    RC522_DENIED, если карта не поддерживает запись UID.
*/
Rc522Status rc522WriteUid(Rc522 *self, const uint8_t uid[4], uint8_t sak);

/* Усыпить карту и выключить шифрование */
void rc522Halt(Rc522 *self);

#ifdef __cplusplus
}
#endif

#endif /* RC522_H */