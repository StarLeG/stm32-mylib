/* Пример: мастер читает Holding-регистры тестового сервера Modbus Sandbox
   (https://modbus-sendbox.electroman.by/), slave 1 (формат значений uint16).

   ВАЖНО: W5500 открывает соединение только по IP-адресу, DNS он не
   поддерживает. IP сервера нужно один раз узнать самому, например:
       ping modbus-sendbox.electroman.by
   и подставить результат ниже. Если адрес сервера сменится,
   обновите его вручную. Если устройство работает не в локальной сети
   этого сервера, а снаружи (через интернет), шлюз (gateway) должен
   реально выпускать трафик наружу - уточните это у своего провайдера
   или в настройках роутера.

   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "w5500.h"
#include "modbus_tcp.h"

extern SPI_HandleTypeDef hspi2; /* SPI, к которому подключён W5500 */

/* USER CODE BEGIN PV */
static W5500 eth;
static ModbusTcpMaster modbus;

uint16_t sandboxRegs[4];          /* сюда читаем регистры песочницы */
ModbusTcpStatus tcpLastStatus;    /* результат последнего опроса, для отладки */
uint8_t tcpExceptionCode;         /* код ошибки, если tcpLastStatus == MODBUS_TCP_EXCEPTION */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_SPI2_Init() */
void modbusTcpMasterSetup(void)
{
    const uint8_t mac[6]     = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 }; /* произвольный локальный MAC */
    const uint8_t ip[4]      = { 192, 168, 1, 177 };  /* свободный IP в вашей сети */
    const uint8_t mask[4]    = { 255, 255, 255, 0 };
    const uint8_t gateway[4] = { 192, 168, 1, 1 };     /* адрес вашего роутера */

    w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
    w5500ConfigNetwork(&eth, mac, ip, mask, gateway);

    modbusTcpMasterInit(&modbus, &eth, 0); /* используем сокет 0 */
}

/* Вызывать в цикле while (1) */
void modbusTcpMasterPoll(void)
{
    const uint8_t serverIp[4] = { 1, 2, 3, 4 }; /* подставьте реальный IP сервера */
    const uint16_t serverPort = 5020;
    const uint8_t unitId = 1; /* slave 1 песочницы - формат uint16 */

    if (!modbusTcpIsConnected(&modbus)) {
        modbusTcpConnect(&modbus, serverIp, serverPort, 10000, 2000);
        return; /* на этот проход цикла достаточно, опрос - со следующего */
    }

    tcpLastStatus = modbusTcpReadHolding(&modbus, unitId, 0, 4, sandboxRegs,
                                        500, &tcpExceptionCode);

    if (tcpLastStatus == MODBUS_TCP_OK) {
        /* sandboxRegs[0..3] - свежие значения с песочницы */
    }

    HAL_Delay(1000); /* публичный сервер не стоит опрашивать слишком часто */
}
