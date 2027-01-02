/* Пример: подключение ESP-01 к Wi-Fi и обмен данными с TCP-сервером.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "esp01.h"

extern UART_HandleTypeDef huart2; /* USART, к которому подключён ESP-01 */

/* USER CODE BEGIN PV */
static Esp01 esp;

EspStatus espWifiStatus;   /* результат подключения к Wi-Fi, для отладки */
uint8_t espIp[4];          /* свой IP-адрес после подключения */
uint8_t espRxBuf[128];
uint16_t espRxLen;
/* USER CODE END PV */

/* Вызвать после MX_USART2_UART_Init(). Модулю нужно 2-3 с после подачи
   питания, прежде чем он начнёт отвечать - см. пункт 3 в esp01.h. */
void espSetup(void)
{
    espInit(&esp, &huart2);

    HAL_Delay(2500);

    if (espTest(&esp, 1000) != ESP_OK) {
        return; /* нет связи с модулем - проверить скорость UART и питание */
    }

    espWifiStatus = espJoinAp(&esp, "MySSID", "MyPassword1234", 15000);
    if (espWifiStatus == ESP_OK) {
        espGetIp(&esp, espIp, 1000);
    }
}

/* Вызывать в цикле while (1) */
void espPoll(void)
{
    if (!espTcpIsConnected(&esp)) {
        espTcpConnect(&esp, "192.168.1.10", 502, 5000);
                             /* IP или доменное имя сервера, свой порт */
        return;
    }

    const uint8_t ping[] = "ping\r\n";
    espTcpSend(&esp, ping, sizeof(ping) - 1, 1000);

    espRxLen = espTcpReceive(&esp, espRxBuf, sizeof(espRxBuf), 500);
    if (espRxLen > 0U) {
        /* espRxBuf[0..espRxLen-1] - ответ сервера */
    }

    HAL_Delay(1000);
}
