# ModBus

Две независимые реализации Modbus: RTU поверх USART и переходника TTL-RS485 и TCP поверх
драйвера [W5500](../Eth/README.md). В обоих вариантах есть мастер и слейв.

Поддержаны функции:

| Код | Функция | Мастер | Слейв |
|---|---|---|---|
| 0x03 | Чтение Holding-регистров | RTU и TCP | RTU и TCP |
| 0x04 | Чтение Input-регистров | RTU и TCP | нет |
| 0x06 | Запись одного регистра | RTU и TCP | RTU и TCP |
| 0x10 | Запись нескольких регистров | RTU и TCP | RTU и TCP |

Функции катушек (0x01, 0x02, 0x05) не реализованы. Режим Modbus ASCII тоже не реализован.

Коды исключений, которые возвращает устройство: 1 — неизвестная функция, 2 — неверный адрес
регистра, 3 — неверное значение, 4 — ошибка на самом устройстве.

## Modbus RTU

Файлы: `RTU/Inc/modbus_rtu.h`, `RTU/Src/modbus_rtu.c`. Примеры — `RTU/Example/`.
Заголовок подключает `main.h` из проекта CubeMX.

### Подключение

Переходник MAX485 (или аналог):

| Вывод MAX485 | Куда |
|---|---|
| RO | RX выбранного USART |
| DI | TX выбранного USART |
| DE и RE | соединить вместе и на один GPIO |
| A, B | линия RS485 |

На концах длинной линии — терминаторы 120 Ом.

В STM32CubeMX: USART асинхронный, скорость и чётность как у всей сети (обычно 9600 8E1 или 8N1,
главное — одинаково на всех устройствах). Вывод DE — `GPIO_Output`, начальный уровень Low,
то есть приём по умолчанию. Для слейва включите прерывание USART в NVIC, мастеру оно не нужно.

### Мастер

Функции мастера блокирующие: ждут ответ до `timeoutMs`. Из прерываний их вызывать нельзя.
Между запросами к разным приборам выдерживайте паузу хотя бы 10 мс.

За один запрос читается не больше 125 регистров, пишется не больше 123.

```c
#include "modbus_rtu.h"

static ModbusBus modbus;
uint16_t sensorRegs[4];
uint8_t exceptionCode = 0;

void modbusMasterSetup(void)   /* после MX_USART2_UART_Init() */
{
    modbusBusInit(&modbus, &huart2, DE_GPIO_Port, DE_Pin);
}

void modbusMasterPoll(void)   /* в цикле, не чаще раза в 10-20 мс */
{
    ModbusStatus st = modbusMasterReadHolding(&modbus, 1, 0, 4, sensorRegs,
                                              200, &exceptionCode);
    if (st == MODBUS_OK) {
        /* sensorRegs[0..3] — свежие значения с устройства по адресу 1 */
    }
}
```

Остальные функции мастера:

```c
modbusMasterReadInput(&modbus, slaveAddr, startReg, count, values, timeoutMs, &exceptionCode);
modbusMasterWriteSingle(&modbus, slaveAddr, reg, value, timeoutMs, &exceptionCode);
modbusMasterWriteMultiple(&modbus, slaveAddr, startReg, values, count, timeoutMs, &exceptionCode);
```

Коды возврата: `MODBUS_OK`, `MODBUS_TIMEOUT` (ответа нет), `MODBUS_CRC_ERROR` (ответ побит),
`MODBUS_INVALID_RESPONSE` (ответ не по протоколу или не на наш запрос), `MODBUS_EXCEPTION`
(устройство вернуло код ошибки, он лежит в `exceptionCode`).

### Слейв

Слейв отдаёт наружу ваш массив Holding-регистров. Массивом владеете вы и можете менять его
из своего кода в любой момент — в ответ уйдёт текущее значение.

Нужны три точки вызова: приём байта из прерывания USART, отсчёт паузы между байтами
раз в миллисекунду и разбор готового кадра в главном цикле.

```c
#include "modbus_rtu.h"

ModbusSlave modbus;            /* без static: видна из stm32f4xx_it.c */
uint16_t holdingRegs[10];      /* регистры 0..9 */

void modbusSlaveSetup(void)
{
    modbusSlaveInit(&modbus, &huart2, DE_GPIO_Port, DE_Pin,
                    1, holdingRegs, 10);   /* адрес в сети 1..247 */
}

void modbusSlavePollLoop(void)   /* в цикле while (1) */
{
    modbusSlavePoll(&modbus);
    holdingRegs[0] = (uint16_t)cardCount;   /* регистры обновляются вашей программой */
}
```

В `stm32f4xx_it.c`:

```c
#include "modbus_rtu.h"
extern ModbusSlave modbus;

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        modbusSlaveOnRxByte(&modbus);
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
    modbusSlaveTick(&modbus);   /* блок USER CODE, раз в 1 мс */
}
```

Кадр считается законченным после паузы `MODBUS_FRAME_GAP_MS` (по умолчанию 4 мс) —
с запасом годится для скоростей от 1200 до 115200 бод.

Вторая линия RS485 — это вторая пара `ModbusBus` и `ModbusSlave` со своим USART
и своим выводом DE. Вызовы `modbusSlaveTick()` и `modbusSlavePoll()` для неё дублируются.

### Если не работает

- `MODBUS_TIMEOUT` — нет ответа. Проверьте адрес, скорость, чётность, линию A/B
  и не перепутаны ли RO и DI.
- `MODBUS_CRC_ERROR` — ответ приходит, но битый: шумы, обрыв, неверная скорость.
- `MODBUS_EXCEPTION` — устройство ответило отказом, код в `exceptionCode`.

## Modbus TCP

Файлы: `TCP/Inc/modbus_tcp.h`, `TCP/Src/modbus_tcp.c`. Примеры — `TCP/Example/`.
Заголовок подключает `w5500.h`, поэтому сначала подключается и настраивается драйвер W5500:
сброс модуля, MAC, IP, маска и шлюз. Как это сделать — в [README драйвера](../Eth/README.md).

W5500 не умеет DNS, так что адрес сервера задаётся четырьмя байтами. Узнать его можно
заранее, например через `ping`.

У модуля 8 независимых сокетов. Каждое соединение — свой `ModbusTcpMaster` или
`ModbusTcpSlave` со своим номером сокета на одном и том же `W5500`.

### Мастер

```c
#include "w5500.h"
#include "modbus_tcp.h"

static W5500 eth;
static ModbusTcpMaster modbus;
uint16_t regs[4];
uint8_t exceptionCode = 0;

void modbusTcpMasterSetup(void)   /* после инициализации eth, см. Eth/README.md */
{
    modbusTcpMasterInit(&modbus, &eth, 0);   /* сокет 0 */
}

void modbusTcpMasterPoll(void)   /* в цикле while (1) */
{
    const uint8_t serverIp[4] = { 192, 168, 1, 10 };

    if (!modbusTcpIsConnected(&modbus)) {
        modbusTcpConnect(&modbus, serverIp, 502, 10000, 2000);
        return;   /* порт сервера 502, свой порт 10000, ждать 2 секунды */
    }

    ModbusTcpStatus st = modbusTcpReadHolding(&modbus, 1, 0, 4, regs,
                                              500, &exceptionCode);
    if (st == MODBUS_TCP_OK) {
        /* regs[0..3] — свежие значения, Unit ID 1 */
    }
}
```

Остальные функции мастера — `modbusTcpReadInput()`, `modbusTcpWriteSingle()`,
`modbusTcpWriteMultiple()` — с теми же аргументами, что и у RTU.
`modbusTcpDisconnect()` разрывает соединение. Если `modbusTcpIsConnected()` вернула
`false`, соединение потеряно и нужно вызвать `modbusTcpConnect()` заново.

Коды возврата: `MODBUS_TCP_OK`, `MODBUS_TCP_TIMEOUT`, `MODBUS_TCP_NOT_CONNECTED`,
`MODBUS_TCP_INVALID_RESPONSE`, `MODBUS_TCP_EXCEPTION`.

В примере `TCP/Example/modbus_tcp_master_example.c` показано чтение регистров тестового
сервера Modbus Sandbox (порт 5020, Unit ID 1).

### Слейв

Слейв поднимает TCP-сервер и отвечает на запросы внешнего мастера. Массив регистров
ваш, обновляйте его когда угодно.

```c
static W5500 eth;
static ModbusTcpSlave modbus;
uint16_t holdingRegs[10];

void modbusTcpSlaveSetup(void)   /* после инициализации eth */
{
    modbusTcpSlaveInit(&modbus, &eth, 0, 502, 1, holdingRegs, 10);
    /* сокет 0, порт 502, Unit ID 1, регистры 0..9 */
}

void modbusTcpSlavePollLoop(void)   /* в цикле while (1) */
{
    modbusTcpSlavePoll(&modbus);
    holdingRegs[0] = (uint16_t)cardCount;
}
```

Слейв отвечает на функции 0x03, 0x06 и 0x10. Чтение Input-регистров (0x04) он не обслуживает.
