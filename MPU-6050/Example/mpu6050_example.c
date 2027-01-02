/* Пример: чтение MPU-6050 раз в 20 мс, с калибровкой гироскопа при старте.
   Добавьте эти фрагменты в блоки USER CODE файла main.c */

#include "main.h"
#include "mpu6050.h"

extern I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static Mpu6050 mpu;

MpuStatus mpuStatus;       /* для отладки */
MpuVector3 accel, gyro;    /* свежие показания: g и °/с */
float mpuTemperature;      /* °C */
/* USER CODE END PV */

/* Вызвать после MX_I2C1_Init() */
void mpuSetup(void)
{
    mpuStatus = mpuInit(&mpu, &hi2c1, false); /* AD0 в GND - адрес 0x68 */
    if (mpuStatus != MPU_OK) {
        return; /* датчик не найден - проверить подключение и адрес */
    }

    /* датчик должен лежать неподвижно в своём рабочем положении на
       время калибровки (около 1 секунды при 500 измерениях) */
    mpuCalibrateGyro(&mpu, 500);
}

/* Вызывать в цикле while (1), например раз в 20 мс */
void mpuPoll(void)
{
    mpuStatus = mpuReadAll(&mpu, &accel, &gyro, &mpuTemperature);

    if (mpuStatus == MPU_OK) {
        /* accel.x/y/z (g), gyro.x/y/z (°/с), mpuTemperature (°C) */
    }

    HAL_Delay(20);
}
