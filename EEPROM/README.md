# W25Q — SPI NOR Flash

Драйвер микросхем SPI NOR Flash серии W25Q (Winbond) и совместимых: чтение, запись
с разбиением на страницы, стирание сектора, блока и всего чипа.

Ёмкость определяется при инициализации по JEDEC ID, отдельно её указывать не нужно.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/w25q.h` | Публичный API |
| `Src/w25q.c` | Реализация |
| `Example/example.c` | Полный пример: стереть, записать, прочитать, сверить |

Заголовок подключает `stm32f4xx_hal.h`. Для другой серии замените эту строку
на заголовок HAL своего контроллера.

## Подключение

| Сигнал | Куда |
|---|---|
| SCK, MISO, MOSI | SPI |
| CS | любой GPIO, выход |

В STM32CubeMX: SPI Full-Duplex Master, 8 бит, MSB First, режим 0 (CPOL Low, CPHA 1 Edge)
или режим 3, NSS — Software. Вывод CS — `GPIO_Output`, начальный уровень High.
Частоту SPI держите в пределах, указанных в паспорте конкретной микросхемы (обычно до 50–80 МГц,
для начала хватает 10 МГц).

## Размеры

| Макрос | Значение |
|---|---|
| `W25Q_PAGE_SIZE` | 256 байт |
| `W25Q_SECTOR_SIZE` | 4 КБ |
| `W25Q_BLOCK32_SIZE` | 32 КБ |
| `W25Q_BLOCK64_SIZE` | 64 КБ |

## API

```c
W25Q_Status W25Q_Init(W25Q_Handle *dev, SPI_HandleTypeDef *hspi,
                      GPIO_TypeDef *cs_port, uint16_t cs_pin);
W25Q_Status W25Q_ReadJEDECID(W25Q_Handle *dev, uint8_t id[3]);

W25Q_Status W25Q_Read(W25Q_Handle *dev, uint32_t addr, uint8_t *buf, uint32_t len);
W25Q_Status W25Q_Write(W25Q_Handle *dev, uint32_t addr, const uint8_t *buf, uint32_t len);
W25Q_Status W25Q_PageProgram(W25Q_Handle *dev, uint32_t addr,
                             const uint8_t *buf, uint16_t len);

W25Q_Status W25Q_EraseSector(W25Q_Handle *dev, uint32_t addr);   /* 4 КБ */
W25Q_Status W25Q_EraseBlock32(W25Q_Handle *dev, uint32_t addr);
W25Q_Status W25Q_EraseBlock64(W25Q_Handle *dev, uint32_t addr);
W25Q_Status W25Q_EraseChip(W25Q_Handle *dev);

W25Q_Status W25Q_WaitBusy(W25Q_Handle *dev, uint32_t timeout_ms);
```

Коды возврата: `W25Q_OK`, `W25Q_ERR_SPI`, `W25Q_ERR_TIMEOUT`, `W25Q_ERR_ID`
(чип не опознан по JEDEC ID), `W25Q_ERR_PARAM`.

`W25Q_Read()` и `W25Q_Write()` работают с любым диапазоном адресов и сами разбивают
запись на страницы по 256 байт. `W25Q_PageProgram()` — низкоуровневый вызов: не больше
256 байт и без пересечения границы страницы.

Стирание адресуется любым байтом внутри области: `W25Q_EraseSector()` сотрёт тот сектор
4 КБ, в который попадает адрес.

## Важно про запись

NOR Flash пишет биты только из 1 в 0. Чтобы записать новые данные поверх старых,
область сначала стирают — стирание возвращает все биты в 1. `W25Q_Write()` этого
не делает, стирание остаётся за вами.

Стирание и запись идут внутри чипа и занимают время: страница — единицы миллисекунд,
сектор — десятки, весь чип — десятки секунд. `W25Q_WaitBusy()` опрашивает бит BUSY
и возвращает `W25Q_ERR_TIMEOUT`, если чип не освободился за отведённое время.

## Пример

```c
#include "w25q.h"

W25Q_Handle flash;

if (W25Q_Init(&flash, &hspi1, FLASH_CS_GPIO_Port, FLASH_CS_Pin) != W25Q_OK) {
    Error_Handler();   /* чип не отвечает или ID не распознан */
}

uint8_t id[3];
W25Q_ReadJEDECID(&flash, id);
/* id[0] — производитель (0xEF у Winbond), id[1] — тип памяти, id[2] — ёмкость.
   Для W25Q64: 0xEF, 0x40, 0x17. Ёмкость в байтах лежит в flash.capacity. */

W25Q_EraseSector(&flash, 0x000000);
W25Q_WaitBusy(&flash, 400);          /* стирание сектора 4 КБ */

uint8_t data[512];
for (int i = 0; i < 512; i++) {
    data[i] = (uint8_t)i;
}
W25Q_Write(&flash, 0x000000, data, sizeof(data));   /* само разобьётся на две страницы */

uint8_t readback[512];
W25Q_Read(&flash, 0x000000, readback, sizeof(readback));
```

Полный пример со сверкой записанного — в `Example/example.c`.

## Если не работает

- `W25Q_ERR_ID` — чип не ответил или ответил не тем. Проверьте питание 3,3 В, вывод CS
  и режим SPI.
- Прочитанное не совпадает с записанным — область не была стёрта перед записью
  или `W25Q_WaitBusy()` не дождался конца стирания.
- `W25Q_ERR_TIMEOUT` на стирании чипа — таймаут мал: полное стирание длится долго,
  дайте десятки секунд.
