/* Пример: устройство само является Modbus TCP-сервером (слейвом) и отвечает
   на запросы внешнего мастера (SCADA, ПЛК, ModbusToolkit и т.п.).
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "w5500.h"
#include "modbus_tcp.h"

extern SPI_HandleTypeDef hspi2;

/* USER CODE BEGIN PV */
static W5500 eth;
static ModbusTcpSlave modbus;

uint16_t holdingRegs[10]; /* регистры 0..9, значения можно менять в своём коде */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_SPI2_Init() */
void modbusTcpSlaveSetup(void)
{
    const uint8_t mac[6]     = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x02 };
    const uint8_t ip[4]      = { 192, 168, 1, 178 };  /* статический адрес устройства */
    const uint8_t mask[4]    = { 255, 255, 255, 0 };
    const uint8_t gateway[4] = { 192, 168, 1, 1 };

    w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
    w5500ConfigNetwork(&eth, mac, ip, mask, gateway);

    modbusTcpSlaveInit(&modbus, &eth, 0, 502, 1, holdingRegs, 10);
                               /* сокет 0, порт 502, Unit ID 1 */
}

/* Вызывать в цикле while (1) */
void modbusTcpSlavePollLoop(void)
{
    modbusTcpSlavePoll(&modbus);

    /* пример: регистр 0 всегда отражает значение счётчика */
    extern volatile uint32_t cardCount;
    holdingRegs[0] = (uint16_t)cardCount;
}
