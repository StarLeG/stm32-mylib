# RFID

Две библиотеки для RFID-модулей на 13,56 МГц: [RC522](#rc522) по SPI и [PN532](#pn532) по I2C.
Обе читают карты ISO 14443A — UID длиной 4, 7 и 10 байт — и работают с блоками MIFARE Classic.
Интерфейсы разные, поэтому и драйверы разные: подключайте тот, который соответствует модулю.

Все функции блокирующие. Из прерываний их вызывать нельзя, и подносить нужно по одной карте.

## RC522

Библиотека для RFID-модуля RC522 по SPI.

### Файлы

| Файл | Назначение |
|---|---|
| `Inc/rc522.h` | Публичный API |
| `Src/rc522.c` | Реализация |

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

## PN532

Драйвер модуля PN532 по I2C. Модуль сам ведёт антиколлизию и выбор карты, поэтому
чтение UID — это одна команда, а не обмен в несколько шагов, как у RC522.

Запись произвольного UID здесь не реализована: у PN532 для «магических» карт нужна
смена прошивки модуля. Чтение и запись блоков MIFARE Classic работают как у RC522.

### Файлы

| Файл | Назначение |
|---|---|
| `Inc/pn532.h` | Публичный API |
| `Src/pn532.c` | Реализация |
| `Example/pn532_example.c` | Чтение UID карты |

### Подключение

Питание модуля — только 3,3 В, 5 В его повредят.

| Вывод PN532 | Куда |
|---|---|
| SCL | I2C SCL |
| SDA | I2C SDA |
| VCC | 3,3 В |
| GND | общий с платой |
| IRQ, RSTO | не подключать |

Переключатели режима на плате выставляются в I2C: обычно оба DIP-переключателя
в положение 1. Адрес на шине фиксированный, `0x24`, и его не меняют.

В STM32CubeMX включите I2C в стандартном режиме, 100 кГц. На 400 кГц модуль тоже
отвечает, но на длинных проводах 100 кГц надёжнее.

### API

```c
Pn532Status pn532Init(Pn532 *self, I2C_HandleTypeDef *i2c);
Pn532Status pn532GetFirmware(Pn532 *self, uint8_t version[4]);

Pn532Status pn532ReadCard(Pn532 *self, Pn532Uid *uid);

Pn532Status pn532Auth(Pn532 *self, Pn532KeyType type, uint8_t block,
                      const uint8_t key[PN532_KEY_SIZE], const Pn532Uid *uid);
Pn532Status pn532ReadBlock(Pn532 *self, uint8_t block, uint8_t data[PN532_BLOCK_SIZE]);
Pn532Status pn532WriteBlock(Pn532 *self, uint8_t block, const uint8_t data[PN532_BLOCK_SIZE]);
```

Коды возврата те же по смыслу, что у RC522: `PN532_OK`, `PN532_NO_CARD`,
`PN532_ERROR`, `PN532_AUTH_FAILED`, `PN532_DENIED`.

`Pn532Uid` устроен так же, как `Rc522Uid`: `bytes[10]`, `size` и `sak`. Блок —
16 байт, ключ — 6 байт, заводской ключ новых карт тот же, `FF FF FF FF FF FF`.

Порядок работы с блоками: `pn532ReadCard()`, затем `pn532Auth()`, затем
`pn532ReadBlock()` или `pn532WriteBlock()`. Запись в блок 0 и в блоки ключей
библиотека запрещает сама.

Модуль не любит опрос чаще раза в 100 мс: при более частом `pn532ReadCard()`
начинает отвечать, что карты нет, хотя она лежит на антенне.

### Пример: чтение UID

```c
#include "pn532.h"

extern I2C_HandleTypeDef hi2c1;
static Pn532 rfid;

void rfidSetup(void)
{
    if (pn532Init(&rfid, &hi2c1) != PN532_OK) {
        return; /* модуль не ответил */
    }
}

void rfidPoll(void)
{
    Pn532Uid uid;

    if (pn532ReadCard(&rfid, &uid) == PN532_OK) {
        /* uid.bytes[0 .. uid.size - 1] — UID карты */
    }
}
```

Полный пример — в `Example/pn532_example.c`.

### Если не работает

- `pn532GetFirmware()` возвращает `PN532_ERROR` — модуль не ответил. Проверьте
  провода, питание 3,3 В и что переключатели стоят в режиме I2C.
- `pn532ReadCard()` возвращает `PN532_NO_CARD`, хотя карта на модуле, — запросы
  идут слишком часто. Поставьте паузу от 100 мс между опросами.
- `PN532_AUTH_FAILED` — ключ не тот. Новые карты идут с заводским
  `FF FF FF FF FF FF`.

