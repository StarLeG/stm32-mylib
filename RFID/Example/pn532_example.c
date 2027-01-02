/* Пример: чтение UID карты модулем PN532 по I2C.
   Добавьте фрагменты в блоки USER CODE файла main.c. */

#include "main.h"
#include "pn532.h"

extern I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static Pn532 rfid;

Pn532Uid cardUid;            /* UID последней прочитанной карты */
Pn532Status cardStatus;      /* для отладки */
/* USER CODE END PV */

/* Вызвать после MX_I2C1_Init() */
void rfidSetup(void)
{
    cardStatus = pn532Init(&rfid, &hi2c1);
    if (cardStatus != PN532_OK) {
        return; /* модуль не ответил - проверить питание и режим I2C */
    }
}

/* Вызывать в цикле while (1), не чаще раза в 100 мс */
void rfidPoll(void)
{
    cardStatus = pn532ReadCard(&rfid, &cardUid);

    if (cardStatus == PN532_OK) {
        /* cardUid.bytes[0..cardUid.size-1] - идентификатор карты */
    }

    HAL_Delay(150);
}
