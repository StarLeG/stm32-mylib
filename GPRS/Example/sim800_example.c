/* Пример: дистанционное управление по SMS - отправляем "STATUS ON"/"STATUS OFF"
   на номер с этой SIM-картой, модуль переключает реле и присылает
   подтверждение тем же способом. Добавьте в блоки USER CODE main.c */

#include "main.h"
#include "sim800.h"
#include <string.h>

extern UART_HandleTypeDef huart3; /* USART, к которому подключён SIM800L */

/* USER CODE BEGIN PV */
static Sim800 sim;

Sim800Status simNetworkStatus; /* для отладки */
uint8_t simRssi;
/* USER CODE END PV */

/* Вызвать после MX_USART3_UART_Init() */
void simSetup(void)
{
    sim800Init(&sim, &huart3);

    HAL_Delay(3000); /* дать модулю время на старт - см. пункт 4 в sim800.h */

    if (sim800Test(&sim, 1000) != SIM800_OK) {
        return; /* нет связи - проверить PWRKEY, питание, скорость UART */
    }

    simNetworkStatus = sim800WaitForNetwork(&sim, 30000);
    sim800GetSignalQuality(&sim, &simRssi, 1000);

    sim800EnableSmsNotify(&sim, 1000); /* включаем уведомления о новых SMS */
}

/* Вызывать в цикле while (1) */
void simPoll(void)
{
    char sender[20];
    char text[140];

    if (!sim800CheckIncomingSms(&sim, sender, sizeof(sender),
                                text, sizeof(text), 100)) {
        return; /* новых сообщений не было */
    }

    if (strcmp(text, "STATUS ON") == 0) {
        HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_SET);
        sim800SendSms(&sim, sender, "Rele vkluchen", 10000);
    } else if (strcmp(text, "STATUS OFF") == 0) {
        HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
        sim800SendSms(&sim, sender, "Rele vykluchen", 10000);
    }
}
