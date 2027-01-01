/*
    Пример использования библиотеки w5500 напрямую, без Modbus TCP.
    Показаны обе роли: клиент (сами подключаемся к серверу) и сервер
    (эхо-сервер - слушаем порт, всё, что прислали, отправляем обратно).

    Добавьте эти фрагменты в блоки USER CODE файла main.c.
*/

#include "main.h"
#include "w5500.h"

extern SPI_HandleTypeDef hspi2; /* SPI, к которому подключён W5500 */

/* USER CODE BEGIN PV */
static W5500 eth;

bool ethLinkUp;            /* есть ли физическая линия Ethernet */
W5500Status clientStatus;  /* результат последнего подключения клиента */
uint8_t clientRxBuf[64];   /* что пришло в ответ от сервера */
uint16_t clientRxLen;
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_SPI2_Init() */
void w5500EthernetSetup(void)
{
    const uint8_t mac[6]     = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 }; /* произвольный локальный MAC */
    const uint8_t ip[4]      = { 192, 168, 1, 177 };  /* свободный IP в вашей сети */
    const uint8_t mask[4]    = { 255, 255, 255, 0 };
    const uint8_t gateway[4] = { 192, 168, 1, 1 };     /* адрес вашего роутера */

    w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
    w5500ConfigNetwork(&eth, mac, ip, mask, gateway);

    ethLinkUp = w5500LinkUp(&eth);
}

/*
    Клиент: сами подключаемся к серверу, отправляем сообщение,
    читаем ответ и закрываем соединение.

    Вызывать один раз, например по кнопке, не каждый проход цикла -
    иначе будет переподключаться сотни раз в секунду.
*/
void w5500ClientDemo(void)
{
    const uint8_t serverIp[4] = { 192, 168, 1, 10 }; /* подставьте реальный адрес */
    const uint16_t serverPort = 7;                   /* подставьте реальный порт */
    const uint16_t ownPort = 10000;                  /* свой исходящий порт, любой свободный */
    const uint8_t socket = 0;                        /* сокет 0 для роли клиента */

    clientStatus = w5500TcpConnect(&eth, socket, serverIp, serverPort,
                                   ownPort, 2000);
    if (clientStatus != W5500_OK) {
        return; /* сервер недоступен или не ответил за 2 секунды */
    }

    const uint8_t message[] = "ping from STM32\r\n";
    w5500TcpSend(&eth, socket, message, sizeof(message) - 1);

    /* ждём ответ до 1 секунды */
    uint32_t start = HAL_GetTick();
    clientRxLen = 0;
    while ((uint32_t)(HAL_GetTick() - start) < 1000U && clientRxLen == 0U) {
        if (w5500TcpAvailable(&eth, socket) > 0U) {
            clientRxLen = w5500TcpReceive(&eth, socket, clientRxBuf,
                                         sizeof(clientRxBuf));
        }
    }

    w5500TcpClose(&eth, socket);
}

/*
    Сервер: слушаем порт, всё, что прислал подключившийся клиент,
    отправляем ему обратно (простой эхо-сервер).

    Вызвать w5500ServerSetup() один раз при старте, w5500ServerPoll() -
    в цикле while (1).
*/
void w5500ServerSetup(void)
{
    const uint8_t socket = 1;     /* другой сокет, чтобы не мешать клиенту */
    const uint16_t port = 8000;

    w5500TcpListen(&eth, socket, port);
}

void w5500ServerPoll(void)
{
    const uint8_t socket = 1;
    uint8_t buf[64];

    W5500SocketState state = w5500TcpState(&eth, socket);

    if (state == W5500_SOCK_CLOSED) {
        /* клиент отключился (или ещё не подключался) - снова слушаем порт */
        w5500TcpListen(&eth, socket, 8000);
        return;
    }
    if (state == W5500_SOCK_CLOSE_WAIT) {
        w5500TcpClose(&eth, socket); /* клиент закрыл соединение со своей стороны */
        return;
    }
    if (state != W5500_SOCK_ESTABLISHED) {
        return; /* ждём подключения */
    }

    uint16_t got = w5500TcpReceive(&eth, socket, buf, sizeof(buf));
    if (got > 0U) {
        w5500TcpSend(&eth, socket, buf, got); /* отправляем то же самое обратно */
    }
}
