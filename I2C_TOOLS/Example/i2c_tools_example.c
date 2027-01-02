/* Пример: диагностика шины I2C при старте (сканер), и восстановление
   шины при сбое во время обычной работы. Добавьте эти фрагменты в
   блоки USER CODE файла main.c */

#include "main.h"
#include "i2c_tools.h"
#include "mpu6050.h"

/* USER CODE BEGIN PV */
static I2cTools tools;

uint8_t foundAddresses[16]; /* адреса устройств, найденных сканером */
uint8_t foundCount;
/* USER CODE END PV */

/* Вызвать после MX_I2C1_Init() */
void i2cDiagSetup(void)
{
    i2cToolsInit(&tools, &hi2c1, SCL_GPIO_Port, SCL_Pin,
                                 SDA_GPIO_Port, SDA_Pin);

    /* разовая диагностика при старте - удобно смотреть через отладчик,
       какие устройства реально видны на шине */
    foundCount = i2cToolsScan(&tools, foundAddresses, 16);
}

/*
    Пример использования восстановления шины: если обычная операция с
    датчиком (здесь - MPU-6050) вернула ошибку, пробуем восстановить
    шину и повторить один раз перед тем, как сдаться.
*/
MpuStatus mpuReadWithRecovery(Mpu6050 *mpu, MpuVector3 *accel,
                              MpuVector3 *gyro, float *temperature)
{
    MpuStatus status = mpuReadAll(mpu, accel, gyro, temperature);

    if (status == MPU_TIMEOUT) {
        i2cToolsRecoverBus(&tools);
        status = mpuReadAll(mpu, accel, gyro, temperature); /* повторная попытка */
    }

    return status;
}
