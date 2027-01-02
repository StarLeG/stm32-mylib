#include "mpu6050.h"

#define REG_SMPLRT_DIV   0x19U
#define REG_CONFIG       0x1AU
#define REG_GYRO_CONFIG  0x1BU
#define REG_ACCEL_CONFIG 0x1CU
#define REG_ACCEL_XOUT_H 0x3BU
#define REG_TEMP_OUT_H   0x41U
#define REG_GYRO_XOUT_H  0x43U
#define REG_PWR_MGMT_1   0x6BU
#define REG_WHO_AM_I     0x75U

#define WHO_AM_I_VALUE 0x68U

#define I2C_TIMEOUT_MS 100U

static const float ACCEL_SCALES[4] = { 16384.0f, 8192.0f, 4096.0f, 2048.0f };
static const float GYRO_SCALES[4]  = { 131.0f, 65.5f, 32.8f, 16.4f };

static HAL_StatusTypeDef writeReg(Mpu6050 *mpu, uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(mpu->i2c, mpu->address, reg,
                             I2C_MEMADD_SIZE_8BIT, &value, 1, I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef readRegs(Mpu6050 *mpu, uint8_t reg, uint8_t *buf,
                                  uint16_t len)
{
    return HAL_I2C_Mem_Read(mpu->i2c, mpu->address, reg,
                            I2C_MEMADD_SIZE_8BIT, buf, len, I2C_TIMEOUT_MS);
}

static int16_t toInt16(const uint8_t *raw)
{
    return (int16_t)(((uint16_t)raw[0] << 8) | raw[1]);
}

MpuStatus mpuInit(Mpu6050 *mpu, I2C_HandleTypeDef *i2c, bool ad0High)
{
    mpu->i2c = i2c;
    mpu->address = (uint8_t)((ad0High ? 0x69U : 0x68U) << 1);
    mpu->gyroBias.x = 0.0f;
    mpu->gyroBias.y = 0.0f;
    mpu->gyroBias.z = 0.0f;

    uint8_t whoAmI;
    if (readRegs(mpu, REG_WHO_AM_I, &whoAmI, 1) != HAL_OK) {
        return MPU_TIMEOUT;
    }
    if (whoAmI != WHO_AM_I_VALUE) {
        return MPU_NOT_FOUND;
    }

    /* выйти из спящего режима (датчик после сброса/питания спит) */
    if (writeReg(mpu, REG_PWR_MGMT_1, 0x00U) != HAL_OK) {
        return MPU_TIMEOUT;
    }
    HAL_Delay(10); /* время на запуск после выхода из сна */

    if (mpuSetAccelRange(mpu, MPU_ACCEL_4G) != MPU_OK) {
        return MPU_TIMEOUT;
    }
    if (mpuSetGyroRange(mpu, MPU_GYRO_500DPS) != MPU_OK) {
        return MPU_TIMEOUT;
    }

    return MPU_OK;
}

MpuStatus mpuSetAccelRange(Mpu6050 *mpu, MpuAccelRange range)
{
    if (writeReg(mpu, REG_ACCEL_CONFIG, (uint8_t)((uint8_t)range << 3)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    mpu->accelScale = ACCEL_SCALES[range];
    return MPU_OK;
}

MpuStatus mpuSetGyroRange(Mpu6050 *mpu, MpuGyroRange range)
{
    if (writeReg(mpu, REG_GYRO_CONFIG, (uint8_t)((uint8_t)range << 3)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    mpu->gyroScale = GYRO_SCALES[range];
    return MPU_OK;
}

MpuStatus mpuReadAccel(Mpu6050 *mpu, MpuVector3 *accelG)
{
    uint8_t raw[6];

    if (readRegs(mpu, REG_ACCEL_XOUT_H, raw, sizeof(raw)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    accelG->x = (float)toInt16(&raw[0]) / mpu->accelScale;
    accelG->y = (float)toInt16(&raw[2]) / mpu->accelScale;
    accelG->z = (float)toInt16(&raw[4]) / mpu->accelScale;

    return MPU_OK;
}

MpuStatus mpuReadGyro(Mpu6050 *mpu, MpuVector3 *gyroDps)
{
    uint8_t raw[6];

    if (readRegs(mpu, REG_GYRO_XOUT_H, raw, sizeof(raw)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    gyroDps->x = (float)toInt16(&raw[0]) / mpu->gyroScale - mpu->gyroBias.x;
    gyroDps->y = (float)toInt16(&raw[2]) / mpu->gyroScale - mpu->gyroBias.y;
    gyroDps->z = (float)toInt16(&raw[4]) / mpu->gyroScale - mpu->gyroBias.z;

    return MPU_OK;
}

MpuStatus mpuReadTemperature(Mpu6050 *mpu, float *temperatureC)
{
    uint8_t raw[2];

    if (readRegs(mpu, REG_TEMP_OUT_H, raw, sizeof(raw)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    *temperatureC = (float)toInt16(raw) / 340.0f + 36.53f;

    return MPU_OK;
}

MpuStatus mpuReadAll(Mpu6050 *mpu, MpuVector3 *accelG, MpuVector3 *gyroDps,
                     float *temperatureC)
{
    uint8_t raw[14];

    /* одна транзакция: ACCEL(6) + TEMP(2) + GYRO(6), регистры идут подряд */
    if (readRegs(mpu, REG_ACCEL_XOUT_H, raw, sizeof(raw)) != HAL_OK) {
        return MPU_TIMEOUT;
    }

    accelG->x = (float)toInt16(&raw[0]) / mpu->accelScale;
    accelG->y = (float)toInt16(&raw[2]) / mpu->accelScale;
    accelG->z = (float)toInt16(&raw[4]) / mpu->accelScale;

    *temperatureC = (float)toInt16(&raw[6]) / 340.0f + 36.53f;

    gyroDps->x = (float)toInt16(&raw[8])  / mpu->gyroScale - mpu->gyroBias.x;
    gyroDps->y = (float)toInt16(&raw[10]) / mpu->gyroScale - mpu->gyroBias.y;
    gyroDps->z = (float)toInt16(&raw[12]) / mpu->gyroScale - mpu->gyroBias.z;

    return MPU_OK;
}

MpuStatus mpuCalibrateGyro(Mpu6050 *mpu, uint16_t samples)
{
    double sumX = 0.0;
    double sumY = 0.0;
    double sumZ = 0.0;

    mpu->gyroBias.x = 0.0f;
    mpu->gyroBias.y = 0.0f;
    mpu->gyroBias.z = 0.0f;

    for (uint16_t i = 0; i < samples; i++) {
        MpuVector3 gyro;

        if (mpuReadGyro(mpu, &gyro) != MPU_OK) {
            return MPU_TIMEOUT;
        }

        sumX += (double)gyro.x;
        sumY += (double)gyro.y;
        sumZ += (double)gyro.z;

        HAL_Delay(2);
    }

    mpu->gyroBias.x = (float)(sumX / (double)samples);
    mpu->gyroBias.y = (float)(sumY / (double)samples);
    mpu->gyroBias.z = (float)(sumZ / (double)samples);

    return MPU_OK;
}
