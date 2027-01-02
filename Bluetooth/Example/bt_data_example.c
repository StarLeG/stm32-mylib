/* Пример: HC-06 уже настроен и сопряжён - просто обмен данными по
   Bluetooth как по обычному UART. Добавьте в блоки USER CODE main.c */

#include "main.h"
#include "bt_module.h"

extern UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */
static BtModule bt;
uint8_t btRxBuf[64];
uint16_t btRxLen;
/* USER CODE END PV */

/* Вызвать после MX_USART3_UART_Init() */
void btSetup(void)
{
    /* KEY/EN и STATE не используем - передаём NULL/0 */
    btInit(&bt, &huart3, BT_HC06, NULL, 0, NULL, 0);
}

/* Вызывать в цикле while (1) */
void btPoll(void)
{
    btRxLen = btReceive(&bt, btRxBuf, sizeof(btRxBuf), 50);

    if (btRxLen > 0U) {
        /* пришли данные от телефона/компьютера - btRxBuf[0..btRxLen-1] */
        btSend(&bt, btRxBuf, btRxLen); /* пример: эхо обратно */
    }
}
