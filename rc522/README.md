# RC522

Библиотека для RFID-модуля RC522 по SPI: карты ISO 14443A, чтение UID длиной 4, 7 и 10 байт,
чтение и запись блоков MIFARE Classic.

Все функции блокирующие. Из прерываний их вызывать нельзя, и подносить нужно по одной карте.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/rc522.h` | Публичный API |
| `Scr/rc522.c` | Реализация |

Заголовок подключает `main.h` из проекта CubeMX.

## Подключение

Питание модуля — только 3,3 В.

| Вывод RC522 | Куда | По умолчанию |
|---|---|---|
| SCK | SPI SCK | PA5 |
| MISO | SPI MISO | PA6 |
| MOSI | SPI MOSI | PA7 |
| SDA (CS) | GPIO, выход | PA4 |
| RST | GPIO, выход | PB0 |
| IRQ | не подключать | — |

В STM32CubeMX: SPI в режиме Full-Duplex Master, 8 бит, MSB First, CPOL Low, CPHA 1 Edge,
NSS — Software, частота не выше 10 Мбит/с. CS и RST — `GPIO_Output`, начальный уровень High.

Выводы по умолчанию переопределяются макросами `RC522_CS_PIN`, `RC522_CS_PORT`,
`RC522_RST_PIN`, `RC522_RST_PORT` до подключения заголовка.

## API

```c
Rc522Status rc522Init(Rc522 *self, SPI_HandleTypeDef *spi);
uint8_t rc522GetVersion(Rc522 *self);

Rc522Status rc522ReadCard(Rc522 *self, Rc522Uid *uid);

Rc522Status rc522Auth(Rc522 *self, Rc522KeyType type, uint8_t block,
                      const uint8_t key[RC522_KEY_SIZE], const Rc522Uid *uid);
Rc522Status rc522ReadBlock(Rc522 *self, uint8_t block, uint8_t data[RC522_BLOCK_SIZE]);
Rc522Status rc522WriteBlock(Rc522 *self, uint8_t block, const uint8_t data[RC522_BLOCK_SIZE]);

Rc522Status rc522WriteUid(Rc522 *self, const uint8_t uid[4], uint8_t sak);
void rc522Halt(Rc522 *self);
```

Коды возврата: `RC522_OK`, `RC522_NO_CARD` (карты нет или она молчит), `RC522_ERROR`
(ошибка обмена, CRC или коллизия), `RC522_AUTH_FAILED` (не подошёл ключ),
`RC522_DENIED` (операция запрещена или карта отказала).

`Rc522Uid` содержит `bytes[10]`, `size` (4, 7 или 10) и `sak` — код типа карты.

Блок MIFARE Classic — 16 байт (`RC522_BLOCK_SIZE`), ключ — 6 байт (`RC522_KEY_SIZE`).
Тип ключа: `RC522_KEY_A` или `RC522_KEY_B`. Заводской ключ новых карт — `FF FF FF FF FF FF`.

Порядок работы с блоками: `rc522Auth()`, затем `rc522ReadBlock()` или `rc522WriteBlock()`,
в конце `rc522Halt()`. Запись в блок 0 и в блоки ключей (3, 7, 11, ...) библиотека
запрещает сама — так случайно не заблокировать сектор.

## Пример: чтение UID

```c
#include "rc522.h"

Rc522 rfid;

/* после MX_SPI1_Init() */
if (rc522Init(&rfid, &hspi1) != RC522_OK) {
    /* модуль не отвечает */
}

uint8_t version = rc522GetVersion(&rfid);   /* обычно 0x91 или 0x92 */

Rc522Uid uid;
if (rc522ReadCard(&rfid, &uid) == RC522_OK) {
    /* uid.bytes[0 .. uid.size - 1] — UID карты */
    rc522Halt(&rfid);
}
```

## Пример: чтение и запись блока

```c
const uint8_t key[RC522_KEY_SIZE] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
const uint8_t block = 4;   /* блок данных сектора 1, не блок ключей */

Rc522Uid uid;
if (rc522ReadCard(&rfid, &uid) == RC522_OK &&
    rc522Auth(&rfid, RC522_KEY_A, block, key, &uid) == RC522_OK) {

    uint8_t data[RC522_BLOCK_SIZE];
    rc522ReadBlock(&rfid, block, data);

    data[0] = 0x42;
    rc522WriteBlock(&rfid, block, data);

    rc522Halt(&rfid);
}
```

## Запись UID

`rc522WriteUid()` пишет новый UID из 4 байт в блок 0 и работает только на «магических»
картах с открытым UID (их ищут как «UID changeable», CUID, Gen1a). Авторизация не нужна.
Обычная карта и заводской брелок UID поменять не дают — функция вернёт `RC522_DENIED`.

```c
Rc522Uid source;
rc522ReadCard(&rfid, &source);          /* считать UID оригинала */
rc522Halt(&rfid);

/* поднести чистую магическую карту */
rc522WriteUid(&rfid, source.bytes, 0x08);   /* 0x08 — тип MIFARE Classic 1K */
```

## Ограничения

Модуль работает на 13,56 МГц и читает только ISO 14443A. Домофонные ключи на 125 кГц
(Em-Marine) он не видит — для них нужен отдельный приёмник.

## Если не работает

- `rc522GetVersion()` возвращает `0x00` или `0xFF` — нет связи по SPI: провода, питание 3,3 В,
  выводы CS и RST.
- У клонов версия бывает и не `0x91`/`0x92` — само по себе это не ошибка, лишь бы не `0x00` и не `0xFF`.
- `RC522_AUTH_FAILED` — ключ не тот. Новые карты идут с заводским `FF FF FF FF FF FF`.
- `rc522WriteUid()` вернула `RC522_DENIED` — карта не магическая, записать UID нельзя.
