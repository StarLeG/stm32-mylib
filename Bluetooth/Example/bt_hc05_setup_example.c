/* Пример: разовая настройка HC-05 - имя, PIN, режим ведомого.
   Выполняется один раз на столе (не в обычном рабочем цикле).
   Добавьте в блоки USER CODE main.c, вызовите один раз, проверьте
   результат через отладчик, затем можно убрать вызов из кода. */

#include "main.h"
#include "bt_module.h"

extern UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */
static BtModule bt;

BtStatus btSetupStatus[3]; /* результаты команд, для отладки */
char btSetupResponse[32];
/* USER CODE END PV */

void bt05ConfigureOnce(void)
{
    btInit(&bt, &huart3, BT_HC05, KEY_GPIO_Port, KEY_Pin, NULL, 0);

    /* 1. входим в AT-режим: поднимаем KEY, затем вручную (!) перезагружаем
       питание модуля - кнопкой или отключив и подключив VCC заново */
    btEnterAtMode(&bt);

    /* ПОСЛЕ перезагрузки модуля с поднятым KEY: */
    btSetUartBaud(&bt, 38400); /* классический AT-режим HC-05 всегда на 38400 */

    btSetupStatus[0] = btSendCommand(&bt, "AT", btSetupResponse,
                                     sizeof(btSetupResponse), 500);
                                     /* ожидаем "OK" - проверка связи */

    btSetupStatus[1] = btSetName(&bt, "MyRobot", 500);
    btSetupStatus[2] = btSetPin(&bt, "1234", 500);
    btSetRole(&bt, false, 500); /* ведомый (slave) - обычный режим для подключения с телефона */

    /* 2. выходим из AT-режима и возвращаем рабочую скорость модуля */
    btExitAtMode(&bt);
    btSetUartBaud(&bt, 9600); /* рабочая скорость HC-05 по умолчанию */
}
