#ifndef MPU6050_H
#define MPU6050_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для трёхосевого гироскопа и акселерометра MPU-6050
    (плата GY-521), шина I2C - используется аппаратная периферия I2C
    STM32, свой протокол реализовывать не нужно.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       VCC - 3.3 или 5 В (у платы GY-521 на борту свой стабилизатор и
       двунаправленные преобразователи уровня на SDA/SCL - в отличие
       от "голого" чипа MPU-6050, эта плата сама приводит сигналы к
       нужному уровню, отдельный делитель напряжения не нужен).
       SDA/SCL - к соответствующим выводам вашего I2C. Подтягивающие
       резисторы обычно уже стоят на самой плате GY-521 - дополнительные
       не нужны (если используете "голый" чип без платы - тогда нужны).
       AD0 - не подключать (или подтянуть к GND) для адреса 0x68
       (используется по умолчанию), подтянуть к VCC для адреса 0x69 -
       пригодится, если на одной шине два датчика MPU-6050 сразу.

    2. CubeMX
       I2Cx: I2C, стандартный (100 кГц) или быстрый (400 кГц) режим -
       оба подходят.

    3. Файлы
       mpu6050.h в Core/Inc, mpu6050.c в Core/Src.
       Для CMake добавить Core/Src/mpu6050.c в target_sources().

    4. Инициализация
       Mpu6050 mpu;
       MpuStatus status = mpuInit(&mpu, &hi2c1, false);
                                                false - AD0 в GND (адрес 0x68)
       if (status != MPU_OK) { ... датчик не найден или не отвечает ... }

       По умолчанию выставляются диапазоны ±4g (акселерометр) и ±500°/с
       (гироскоп) - разумные значения для большинства задач. Сменить:
       mpuSetAccelRange(&mpu, MPU_ACCEL_8G);
       mpuSetGyroRange(&mpu, MPU_GYRO_1000DPS);

    5. Калибровка гироскопа (важно - дешёвые платы ощутимо "плывут")
       Держите датчик неподвижно в его РАБОЧЕМ положении (как он будет
       закреплён в устройстве - угол наклона важен для акселерометра,
       но калибровка ниже касается только гироскопа):
       mpuCalibrateGyro(&mpu, 500);   500 измерений, занимает около 1 с

       После этого mpuReadGyro()/mpuReadAll() автоматически вычитают
       найденное смещение. Акселерометр отдельно не калибруется -
       работайте с его сырыми значениями в g, учитывая, что показания
       по оси, направленной "вверх", должны быть около 1.0, а не 0.

    6. Чтение
       MpuVector3 accel, gyro;
       float temperature;

       mpuReadAll(&mpu, &accel, &gyro, &temperature);
                   accel.x/y/z - в g, gyro.x/y/z - в °/с, temperature - °C

       Либо по отдельности: mpuReadAccel(), mpuReadGyro(),
       mpuReadTemperature() - если всё сразу не нужно.

    7. Если не работает
       MPU_NOT_FOUND: WHO_AM_I не совпал - проверить адрес (AD0, пункт 1),
       подключение SDA/SCL, что I2C в CubeMX реально настроен и
       инициализирован до mpuInit().
       MPU_TIMEOUT: нет ответа на шине - проверить питание платы,
       что SDA/SCL не перепутаны местами, и что никакое другое
       устройство на шине не удерживает линию (адресный конфликт).
       Показания гироскопа "плывут" со временем даже после калибровки:
       это нормально для дешёвых MEMS-гироскопов (интеграционный дрейф) -
       для длительной ориентации нужен комплементарный/Калман-фильтр
       с акселерометром, простая калибровка смещения его не устраняет
       полностью.
*/

#include <stdbool.h>
#include <stdint.h>

#include "stm32_family.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MPU_ACCEL_2G = 0,
    MPU_ACCEL_4G,
    MPU_ACCEL_8G,
    MPU_ACCEL_16G
} MpuAccelRange;

typedef enum {
    MPU_GYRO_250DPS = 0,
    MPU_GYRO_500DPS,
    MPU_GYRO_1000DPS,
    MPU_GYRO_2000DPS
} MpuGyroRange;

typedef enum {
    MPU_OK = 0,
    MPU_TIMEOUT,   /* нет ответа на шине I2C */
    MPU_NOT_FOUND  /* WHO_AM_I не совпал с ожидаемым значением */
} MpuStatus;

typedef struct {
    float x;
    float y;
    float z;
} MpuVector3;

typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;     /* уже в 8-битном формате HAL (адрес << 1) */
    float accelScale;     /* LSB на 1g, зависит от выбранного диапазона */
    float gyroScale;      /* LSB на 1°/с, зависит от выбранного диапазона */
    MpuVector3 gyroBias;  /* вычитается автоматически из показаний гироскопа */
} Mpu6050;

/* Настройка, проверка связи (WHO_AM_I) и выход из спящего режима.
   ad0High - состояние вывода AD0 (false - GND, адрес 0x68; true - VCC,
   адрес 0x69). Ставит диапазоны по умолчанию: ±4g и ±500°/с. */
MpuStatus mpuInit(Mpu6050 *mpu, I2C_HandleTypeDef *i2c, bool ad0High);

MpuStatus mpuSetAccelRange(Mpu6050 *mpu, MpuAccelRange range);
MpuStatus mpuSetGyroRange(Mpu6050 *mpu, MpuGyroRange range);

/* Калибровка нулевой точки гироскопа - датчик должен быть НЕПОДВИЖЕН
   в своём рабочем положении. samples - число измерений для усреднения
   (300-1000 - разумный диапازон, больше - точнее, но дольше). */
MpuStatus mpuCalibrateGyro(Mpu6050 *mpu, uint16_t samples);

MpuStatus mpuReadAccel(Mpu6050 *mpu, MpuVector3 *accelG);       /* в g */
MpuStatus mpuReadGyro(Mpu6050 *mpu, MpuVector3 *gyroDps);       /* в °/с, со смещением из калибровки */
MpuStatus mpuReadTemperature(Mpu6050 *mpu, float *temperatureC);

/* Прочитать всё разом одной транзакцией I2C - эффективнее трёх отдельных
   вызовов, если нужны все три величины сразу. */
MpuStatus mpuReadAll(Mpu6050 *mpu, MpuVector3 *accelG, MpuVector3 *gyroDps,
                     float *temperatureC);

#ifdef __cplusplus
}
#endif

#endif /* MPU6050_H */
