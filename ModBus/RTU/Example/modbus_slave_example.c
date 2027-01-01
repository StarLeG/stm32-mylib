/* Пример: устройство само является Modbus-слейвом и отвечает на запросы
   внешнего мастера (например, SCADA или другого контроллера).
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "modbus_rtu.h"

extern UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static ModbusSlave modbus;

uint16_t holdingRegs[10]; /* регистры 0..9, значения можно менять в своём коде */
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_USART2_UART_Init() */
void modbusSlaveSetup(void)
{
    const uint8_t slaveAddress = 1; /* адрес в сети Modbus, 1..247 */

    modbusSlaveInit(&modbus, &huart2, DE_GPIO_Port, DE_Pin,
                    slaveAddress, holdingRegs, 10);
}

/* Вызывать в цикле while (1) */
void modbusSlavePollLoop(void)
{
    modbusSlavePoll(&modbus);

    /* пример: регистр 0 всегда отражает значение счётчика */
    extern volatile uint32_t cardCount;
    holdingRegs[0] = (uint16_t)cardCount;
}

/*
    Файл stm32f4xx_it.c:

    USER CODE BEGIN Includes:
        #include "modbus_rtu.h"
        extern ModbusSlave modbus; -- если modbus объявлен не static в main.c

    void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
    {
        if (huart->Instance == USART2) {
            modbusSlaveOnRxByte(&modbus);
        }
    }

    void SysTick_Handler(void)
    {
        HAL_IncTick();
        // USER CODE BEGIN SysTick_IRQn 1
        modbusSlaveTick(&modbus);
        // USER CODE END SysTick_IRQn 1
    }
*/
