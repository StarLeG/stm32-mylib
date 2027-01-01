# W5500

Драйвер модуля Ethernet W5500 по SPI для STM32 (HAL). Библиотека даёт только сетевой
уровень: сброс модуля, настройка MAC и IP, TCP-сокеты в роли клиента и сервера.

Протокола прикладного уровня здесь нет. Для Modbus TCP есть отдельная библиотека
[ModBus](../ModBus/README.md), которая использует этот драйвер как транспорт.

DHCP и DNS не реализованы. IP-адрес модуля и адрес удалённого сервера задаются вручную,
четырьмя байтами.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/w5500.h` | Публичный API |
| `Src/w5500.c` | Реализация |
| `Example/w5500_example.c` | Клиент и эхо-сервер на двух сокетах |

Заголовок подключает `main.h` из проекта CubeMX.

## Подключение

Питание модуля — только 3,3 В.

| Сигнал | Куда |
|---|---|
| SCK, MISO, MOSI | SPI |
| SDA / CS | любой GPIO, выход |
| RST | любой GPIO, выход |

В STM32CubeMX: SPI Full-Duplex Master, 8 бит, MSB First, CPOL Low, CPHA 1 Edge,
NSS — Software. Частота до 33 МГц, с запасом берите 10–20 МГц. CS и RST —
`GPIO_Output`, начальный уровень High.

## API

```c
void w5500Init(W5500 *eth, SPI_HandleTypeDef *spi,
               GPIO_TypeDef *csPort, uint16_t csPin,
               GPIO_TypeDef *rstPort, uint16_t rstPin);
void w5500ConfigNetwork(W5500 *eth, const uint8_t mac[6], const uint8_t ip[4],
                        const uint8_t mask[4], const uint8_t gateway[4]);
bool w5500LinkUp(W5500 *eth);

W5500Status w5500TcpConnect(W5500 *eth, uint8_t socket, const uint8_t destIp[4],
                            uint16_t destPort, uint16_t srcPort, uint32_t timeoutMs);
W5500Status w5500TcpListen(W5500 *eth, uint8_t socket, uint16_t port);

W5500SocketState w5500TcpState(W5500 *eth, uint8_t socket);
bool w5500TcpIsConnected(W5500 *eth, uint8_t socket);
uint16_t w5500TcpAvailable(W5500 *eth, uint8_t socket);
uint16_t w5500TcpReceive(W5500 *eth, uint8_t socket, uint8_t *buf, uint16_t maxLen);
bool w5500TcpSend(W5500 *eth, uint8_t socket, const uint8_t *data, uint16_t len);
void w5500TcpClose(W5500 *eth, uint8_t socket);
```

Коды возврата: `W5500_OK`, `W5500_ERROR`, `W5500_TIMEOUT`.

Состояния сокета: `W5500_SOCK_CLOSED`, `W5500_SOCK_LISTEN`, `W5500_SOCK_ESTABLISHED`,
`W5500_SOCK_CLOSE_WAIT` и `W5500_SOCK_OTHER` для переходных состояний.

У W5500 аппаратно 8 независимых сокетов, номера 0..7. Клиент и сервер могут работать
одновременно на разных сокетах.

MAC берите локально администрируемый: второй бит первого байта поднят, например
`02:00:00:00:00:01`. Такой адрес не пересекается с выданными производителям.

## Пример: настройка

```c
#include "w5500.h"

static W5500 eth;

void ethernetSetup(void)   /* после MX_GPIO_Init() и MX_SPI2_Init() */
{
    const uint8_t mac[6]     = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 };
    const uint8_t ip[4]      = { 192, 168, 1, 177 };   /* свободный адрес в сети */
    const uint8_t mask[4]    = { 255, 255, 255, 0 };
    const uint8_t gateway[4] = { 192, 168, 1, 1 };     /* адрес роутера */

    w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
    w5500ConfigNetwork(&eth, mac, ip, mask, gateway);
}
```

## Пример: TCP-клиент

Подключаемся, отправляем строку, ждём ответ и закрываем соединение. Вызывать разово,
а не каждый проход цикла — иначе модуль будет переподключаться сотни раз в секунду.

```c
void clientDemo(void)
{
    const uint8_t serverIp[4] = { 192, 168, 1, 10 };
    const uint8_t socket = 0;

    if (w5500TcpConnect(&eth, socket, serverIp, 7, 10000, 2000) != W5500_OK) {
        return;   /* сервер недоступен или не ответил за 2 секунды */
    }

    const uint8_t message[] = "ping from STM32\r\n";
    w5500TcpSend(&eth, socket, message, sizeof(message) - 1);

    uint8_t buf[64];
    uint32_t start = HAL_GetTick();
    uint16_t got = 0;
    while ((uint32_t)(HAL_GetTick() - start) < 1000U && got == 0U) {
        if (w5500TcpAvailable(&eth, socket) > 0U) {
            got = w5500TcpReceive(&eth, socket, buf, sizeof(buf));
        }
    }

    w5500TcpClose(&eth, socket);
}
```

`w5500TcpSend()` возвращает `false`, если в буфере модуля не хватило места.

## Пример: эхо-сервер

Слушаем порт и отправляем обратно всё, что прислал клиент. Когда клиент отключается,
сокет переходит в `CLOSED` — его нужно снова поставить на прослушку.

```c
void serverSetup(void)
{
    w5500TcpListen(&eth, 1, 8000);   /* сокет 1, чтобы не мешать клиенту на сокете 0 */
}

void serverPoll(void)   /* в цикле while (1) */
{
    const uint8_t socket = 1;
    W5500SocketState state = w5500TcpState(&eth, socket);

    if (state == W5500_SOCK_CLOSED) {
        w5500TcpListen(&eth, socket, 8000);
        return;
    }
    if (state == W5500_SOCK_CLOSE_WAIT) {
        w5500TcpClose(&eth, socket);
        return;
    }
    if (state != W5500_SOCK_ESTABLISHED) {
        return;
    }

    uint8_t buf[64];
    uint16_t got = w5500TcpReceive(&eth, socket, buf, sizeof(buf));
    if (got > 0U) {
        w5500TcpSend(&eth, socket, buf, got);
    }
}
```

`w5500TcpReceive()` возвращает, сколько байт реально прочитано, и может вернуть 0.

## Если не работает

- `w5500LinkUp()` возвращает `false` — нет линка: кабель, свитч, питание модуля.
- `w5500TcpConnect()` возвращает `W5500_TIMEOUT` — сервер недоступен. Проверьте его IP,
  порт и не режет ли соединение роутер. Если сервер за пределами локальной сети,
  шлюз должен выпускать трафик наружу.
- IP сервера, заданного доменным именем, узнаётся заранее, например через `ping`:
  DNS библиотека не поддерживает.
