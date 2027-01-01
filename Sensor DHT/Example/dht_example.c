/* Пример: опрос датчика DHT22/AM2302 раз в 3 секунды.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "dht.h"

extern TIM_HandleTypeDef htim2; /* свободный таймер, 1 мкс на тик - см. dht.h */

/* USER CODE BEGIN PV */
static Dht dht;

float dhtHumidity;       /* %, свежее при dhtLastStatus == DHT_OK */
float dhtTemperature;    /* °C */
DhtStatus dhtLastStatus;
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() и MX_TIM2_Init() */
void dhtSetup(void)
{
    HAL_TIM_Base_Start(&htim2); /* таймер должен уже считать, библиотека его не запускает */

    dhtInit(&dht, &htim2, DHT_GPIO_Port, DHT_Pin, DHT_TYPE_DHT22);
}

/* Вызывать в цикле while (1), не чаще раза в 2 секунды (DHT22/DHT21)
   или раза в секунду (DHT11) */
void dhtPoll(void)
{
    dhtLastStatus = dhtRead(&dht, &dhtHumidity, &dhtTemperature);

    if (dhtLastStatus == DHT_OK) {
        /* dhtHumidity, dhtTemperature - свежие показания */
    }

    HAL_Delay(3000);
}
