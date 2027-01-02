#ifndef W5500_H
#define W5500_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Драйвер модуля Ethernet W5500 (STM32F4, HAL, SPI).
    Даёт только сетевой уровень: настройка MAC/IP и работа с TCP-сокетами
    (клиент и сервер). Протокол верхнего уровня (например, Modbus TCP) -
    отдельная библиотека modbus_tcp.h, которая использует эту как транспорт.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение (питание модуля только 3,3 В)
       SCK  - любой SPI SCK      SDA/CS  - любой GPIO (CS_Pin)
       MISO - SPI MISO           RST     - любой GPIO (RST_Pin)
       MOSI - SPI MOSI

    2. CubeMX
       SPIx: Full-Duplex Master, 8 бит, MSB First, CPOL Low, CPHA 1 Edge,
             NSS Software, частота до 33 МГц (с запасом - 10-20 МГц).
       CS_Pin и RST_Pin: GPIO_Output, начальный уровень High.

    3. Файлы
       w5500.h в Core/Inc, w5500.c в Core/Src.
       Для CMake добавить Core/Src/w5500.c в target_sources().

    4. Инициализация (после MX_SPIx_Init())
       W5500 eth;
       w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
       w5500ConfigNetwork(&eth, mac, ip, mask, gateway);  -- см. ниже

       DHCP и DNS не реализованы: IP-адрес и адрес удалённого сервера
       нужно знать заранее и прописать как 4 байта (например, подсмотреть
       через ping доменного имени, если сервер снаружи локальной сети).

       uint8_t mac[6]     = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 }; (любой
                              локально администрируемый адрес, бит 0x02
                              в первом байте - признак "самодельного" MAC)
       uint8_t ip[4]      = { 192, 168, 1, 177 };   свободный адрес в сети
       uint8_t mask[4]    = { 255, 255, 255, 0 };
       uint8_t gateway[4] = { 192, 168, 1, 1 };     адрес роутера

    5. TCP-клиент (модуль сам подключается к серверу)
       uint8_t serverIp[4] = { 192, 168, 1, 10 };
       w5500TcpConnect(&eth, 0, serverIp, 502, 10000, 2000);
                                   сокет 0, порт сервера 502, свой порт
                                   10000, ждать подключения 2000 мс

       if (w5500TcpIsConnected(&eth, 0)) {
           w5500TcpSend(&eth, 0, data, len);
           uint16_t got = w5500TcpReceive(&eth, 0, buf, sizeof(buf));
       }

    6. TCP-сервер (ждём, пока подключится внешний мастер/клиент)
       w5500TcpListen(&eth, 0, 502);   открыть порт 502 на сокете 0

       В цикле проверять w5500TcpState(): когда ESTABLISHED - клиент
       подключился, можно работать через Send/Receive. Когда CLOSED -
       клиент отключился, нужно снова вызвать w5500TcpListen().

    7. Сокеты
       Модуль аппаратно даёт 8 независимых сокетов (0..7), можно держать
       разные соединения одновременно, указывая разные номера.

    8. Если не работает
       w5500LinkUp() вернула false: нет линка (кабель, свитч, автосогласование).
       w5500TcpConnect() вернула W5500_TIMEOUT: сервер недоступен -
       проверить его IP, порт, не блокирует ли файрвол/роутер соединение.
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

typedef enum {
    W5500_OK = 0,
    W5500_ERROR,
    W5500_TIMEOUT
} W5500Status;

/* Состояние TCP-сокета (упрощено до того, что нужно пользователю) */
typedef enum {
    W5500_SOCK_CLOSED = 0,
    W5500_SOCK_LISTEN,
    W5500_SOCK_ESTABLISHED,
    W5500_SOCK_CLOSE_WAIT,
    W5500_SOCK_OTHER /* переходное состояние (открытие/закрытие) */
} W5500SocketState;

typedef struct {
    SPI_HandleTypeDef *spi;
    GPIO_TypeDef *csPort;
    uint16_t csPin;
    GPIO_TypeDef *rstPort;
    uint16_t rstPin;
} W5500;

/* Сброс модуля и подготовка к работе */
void w5500Init(W5500 *eth, SPI_HandleTypeDef *spi,
              GPIO_TypeDef *csPort, uint16_t csPin,
              GPIO_TypeDef *rstPort, uint16_t rstPin);

/* Задать MAC, IP, маску и шлюз. Каждый адрес - массив из нужного числа байт. */
void w5500ConfigNetwork(W5500 *eth, const uint8_t mac[6], const uint8_t ip[4],
                        const uint8_t mask[4], const uint8_t gateway[4]);

/* Физическая линия Ethernet поднята (кабель воткнут, линк есть) */
bool w5500LinkUp(W5500 *eth);

/* ---------- TCP ---------- */

/* Подключиться как клиент к удалённому серверу. Сам открывает и закрывает
   сокет при необходимости. srcPort - свой исходящий порт (любой свободный). */
W5500Status w5500TcpConnect(W5500 *eth, uint8_t socket, const uint8_t destIp[4],
                            uint16_t destPort, uint16_t srcPort,
                            uint32_t timeoutMs);

/* Слушать входящие подключения на указанном порту (роль сервера) */
W5500Status w5500TcpListen(W5500 *eth, uint8_t socket, uint16_t port);

/* Текущее состояние сокета */
W5500SocketState w5500TcpState(W5500 *eth, uint8_t socket);

/* Удобный сокращённый вызов: сокет в состоянии ESTABLISHED */
bool w5500TcpIsConnected(W5500 *eth, uint8_t socket);

/* Сколько байт уже пришло и готово к чтению */
uint16_t w5500TcpAvailable(W5500 *eth, uint8_t socket);

/* Прочитать до maxLen байт, вернуть сколько реально прочитано (может быть 0) */
uint16_t w5500TcpReceive(W5500 *eth, uint8_t socket, uint8_t *buf,
                         uint16_t maxLen);

/* Отправить len байт. false, если в буфере модуля не хватило места. */
bool w5500TcpSend(W5500 *eth, uint8_t socket, const uint8_t *data,
                  uint16_t len);

/* Разорвать соединение и закрыть сокет */
void w5500TcpClose(W5500 *eth, uint8_t socket);

#ifdef __cplusplus
}
#endif

#endif /* W5500_H */
