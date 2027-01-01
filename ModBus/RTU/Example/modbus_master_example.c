/* Пример: мастер опрашивает одно устройство в сети Modbus RTU.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "modbus_rtu.h"

extern UART_HandleTypeDef huart2; /* USART, назначенный под RS485 в CubeMX */

/* USER CODE BEGIN PV */
static ModbusBus modbus;

uint16_t sensorRegs[4];        /* сюда читаем регистры устройства */
ModbusStatus modbusLastStatus; /* результат последнего опроса, для отладки */
uint8_t modbusExceptionCode;   /* код ошибки, если modbusLastStatus == MODBUS_EXCEPTION */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_USART2_UART_Init() */
void modbusMasterSetup(void)
{
    modbusBusInit(&modbus, &huart2, DE_GPIO_Port, DE_Pin);
}

/* Вызывать в цикле while (1), не чаще, чем раз в 10-20 мс */
void modbusMasterPoll(void)
{
    const uint8_t slaveAddress = 1;   /* адрес опрашиваемого прибора */
    const uint16_t startReg = 0;      /* с какого регистра читать */
    const uint16_t count = 4;         /* сколько регистров читать */

    modbusLastStatus = modbusMasterReadHolding(&modbus, slaveAddress,
                                               startReg, count, sensorRegs,
                                               200, &modbusExceptionCode);

    if (modbusLastStatus == MODBUS_OK) {
        /* sensorRegs[0..3] - свежие значения */
    }
}
