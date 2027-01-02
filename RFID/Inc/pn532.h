#ifndef PN532_H
#define PN532_H

/*
    author: Oleg Starinskiy
    date: 03.01.2027

    Библиотека для RFID-модуля PN532 (STM32, HAL, I2C).
    Карты ISO 14443A: чтение UID (4/7/10 байт),
    чтение и запись блоков MIFARE Classic.

    Модуль сам ведёт антиколлизию и выбор карты, поэтому обмен проще,
    чем у RC522: одна команда возвращает готовый UID.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение (питание модуля только 3,3 В, 5 В его повредят)
       SCL - к SCL вашего I2C
       SDA - к SDA вашего I2C
       Переключатели режима на плате выставить в I2C
       (обычно оба DIP-переключателя в положение 1).
       IRQ и RSTO - не подключать.

    2. CubeMX
       I2Cx: стандартный режим 100 кГц. На 400 кГц модуль тоже
       отвечает, но 100 кГц надёжнее на длинных проводах.

    3. Файлы
       pn532.h в Core/Inc, pn532.c в Core/Src.
       Для CMake добавить Core/Src/pn532.c в target_sources().

    4. Использование
       Pn532 rfid;
       pn532Init(&rfid, &hi2c1);          после MX_I2C_Init()

       Pn532Uid uid;
       if (pn532ReadCard(&rfid, &uid) == PN532_OK) {
           ... uid.bytes, uid.size ...
       }

    5. Блоки MIFARE Classic (по 16 байт)
       pn532Auth() -> pn532ReadBlock() / pn532WriteBlock().
       Заводской ключ новых карт: FF FF FF FF FF FF.
       Запись в блок 0 и в блоки ключей (3, 7, 11, ...) запрещена
       библиотекой, чтобы случайно не заблокировать сектор.

    6. Ограничения
       Подносить по одной карте. Функции блокирующие,
       из прерываний не вызывать.
       Запись произвольного UID ("магические" карты) не реализована:
       у PN532 для этого нужна смена прошивки модуля.
       Домофонные ключи на 125 кГц (Em-Marine) этот модуль не читает.

    7. Если не работает
       pn532GetFirmware() вернула PN532_ERROR: модуль не ответил.
       Проверить провода, питание 3,3 В и что переключатели стоят
       в режиме I2C. Адрес фиксированный, 0x24, его не меняют.
       pn532ReadCard() возвращает PN532_NO_CARD, хотя карта лежит
       на модуле: увеличьте паузу между опросами, модуль не любит
       запросы чаще раза в 100 мс.
*/

#include <stdint.h>

#include "stm32_family.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PN532_BLOCK_SIZE  16U
#define PN532_KEY_SIZE    6U

/* Результат выполнения */
typedef enum {
    PN532_OK = 0,
    PN532_NO_CARD,      /* карты нет в поле */
    PN532_ERROR,        /* модуль не ответил или ответ повреждён */
    PN532_AUTH_FAILED,  /* не подошёл ключ */
    PN532_DENIED        /* запрещённая операция или отказ карты */
} Pn532Status;

/* Тип ключа MIFARE Classic */
typedef enum {
    PN532_KEY_A = 0x60,
    PN532_KEY_B = 0x61
} Pn532KeyType;

/* Идентификатор карты */
typedef struct {
    uint8_t bytes[10];
    uint8_t size;       /* 4, 7 или 10 */
    uint8_t sak;        /* код типа карты */
} Pn532Uid;

/* Описание модуля */
typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;    /* 7-битный, фиксированный 0x24 */
} Pn532;

/* Проверка связи и перевод в режим работы с картами.
   PN532_ERROR, если модуль не отвечает. */
Pn532Status pn532Init(Pn532 *self, I2C_HandleTypeDef *i2c);

/* Версия прошивки модуля. PN532_ERROR, если не ответил. */
Pn532Status pn532GetFirmware(Pn532 *self, uint8_t version[4]);

/* Найти карту в поле и прочитать её UID */
Pn532Status pn532ReadCard(Pn532 *self, Pn532Uid *uid);

/* Авторизация блока ключом. После неё карту можно читать и писать,
   пока она в поле. */
Pn532Status pn532Auth(Pn532 *self, Pn532KeyType type, uint8_t block,
                      const uint8_t key[PN532_KEY_SIZE], const Pn532Uid *uid);

/* Прочитать блок после авторизации */
Pn532Status pn532ReadBlock(Pn532 *self, uint8_t block,
                           uint8_t data[PN532_BLOCK_SIZE]);

/* Записать блок после авторизации */
Pn532Status pn532WriteBlock(Pn532 *self, uint8_t block,
                            const uint8_t data[PN532_BLOCK_SIZE]);

#ifdef __cplusplus
}
#endif

#endif /* PN532_H */
