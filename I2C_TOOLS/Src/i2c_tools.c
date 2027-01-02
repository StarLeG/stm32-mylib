#include "i2c_tools.h"

#define REG_TIMEOUT_MS 100U
#define MUX_TIMEOUT_MS 100U

static uint32_t pinPosition(uint16_t pin)
{
    uint32_t position = 0;

    while ((pin & (1U << position)) == 0U) {
        position++;
    }

    return position;
}

void i2cToolsInit(I2cTools *tools, I2C_HandleTypeDef *i2c,
                  GPIO_TypeDef *sclPort, uint16_t sclPin,
                  GPIO_TypeDef *sdaPort, uint16_t sdaPin)
{
    tools->i2c = i2c;
    tools->sclPort = sclPort;
    tools->sclPin = sclPin;
    tools->sdaPort = sdaPort;
    tools->sdaPin = sdaPin;
}

uint8_t i2cToolsScan(I2cTools *tools, uint8_t *found, uint8_t maxCount)
{
    uint8_t count = 0;

    /* 0x03..0x77 - рабочий диапазон 7-битных адресов, как у i2cdetect
       по умолчанию (адреса за его пределами зарезервированы протоколом) */
    for (uint8_t addr = 0x03U; addr <= 0x77U && count < maxCount; addr++) {
        if (HAL_I2C_IsDeviceReady(tools->i2c, (uint16_t)(addr << 1), 2, 5)
            == HAL_OK) {
            found[count] = addr;
            count++;
        }
    }

    return count;
}

HAL_StatusTypeDef i2cToolsReadReg(I2cTools *tools, uint8_t address,
                                  uint8_t reg, uint8_t *value)
{
    return HAL_I2C_Mem_Read(tools->i2c, (uint16_t)(address << 1), reg,
                            I2C_MEMADD_SIZE_8BIT, value, 1, REG_TIMEOUT_MS);
}

HAL_StatusTypeDef i2cToolsWriteReg(I2cTools *tools, uint8_t address,
                                   uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(tools->i2c, (uint16_t)(address << 1), reg,
                             I2C_MEMADD_SIZE_8BIT, &value, 1, REG_TIMEOUT_MS);
}

HAL_StatusTypeDef i2cToolsDump(I2cTools *tools, uint8_t address,
                               uint8_t startReg, uint8_t *buf, uint16_t count)
{
    return HAL_I2C_Mem_Read(tools->i2c, (uint16_t)(address << 1), startReg,
                            I2C_MEMADD_SIZE_8BIT, buf, count, 200U);
}

void i2cToolsRecoverBus(I2cTools *tools)
{
    uint32_t sclShift = pinPosition(tools->sclPin) * 2U;
    uint32_t sdaShift = pinPosition(tools->sdaPin) * 2U;

    /* временно переводим SCL в выход, SDA в вход - меняем только MODER,
       регистр AFR (выбор альтернативной функции I2C) не трогаем, так
       что в конце достаточно вернуть MODER обратно в режим AF */
    tools->sclPort->MODER = (tools->sclPort->MODER & ~(3UL << sclShift))
                           | (1UL << sclShift);
    tools->sdaPort->MODER &= ~(3UL << sdaShift);

    for (uint8_t i = 0; i < 9U; i++) {
        if ((tools->sdaPort->IDR & tools->sdaPin) != 0U) {
            break; /* SDA уже отпущена устройством - этого достаточно */
        }

        tools->sclPort->BSRR = (uint32_t)tools->sclPin << 16; /* SCL низко */
        HAL_Delay(1);
        tools->sclPort->BSRR = tools->sclPin;                 /* SCL высоко */
        HAL_Delay(1);
    }

    /* формируем STOP вручную: SDA низко при высоком SCL, затем SDA
       поднимается, пока SCL остаётся высоким - это и есть условие STOP */
    tools->sdaPort->MODER = (tools->sdaPort->MODER & ~(3UL << sdaShift))
                           | (1UL << sdaShift);
    tools->sdaPort->BSRR = (uint32_t)tools->sdaPin << 16;
    HAL_Delay(1);
    tools->sclPort->BSRR = tools->sclPin;
    HAL_Delay(1);
    tools->sdaPort->BSRR = tools->sdaPin;
    HAL_Delay(1);

    /* возвращаем оба вывода в режим альтернативной функции (I2C) */
    tools->sclPort->MODER = (tools->sclPort->MODER & ~(3UL << sclShift))
                           | (2UL << sclShift);
    tools->sdaPort->MODER = (tools->sdaPort->MODER & ~(3UL << sdaShift))
                           | (2UL << sdaShift);

    /* на всякий случай сбрасываем и сам периферийный блок I2C */
    HAL_I2C_DeInit(tools->i2c);
    HAL_I2C_Init(tools->i2c);
}

HAL_StatusTypeDef i2cToolsEepromRead(I2cTools *tools, uint8_t address,
                                     uint16_t memAddr, bool use16BitAddr,
                                     uint8_t *buf, uint16_t len)
{
    uint16_t addrSize = use16BitAddr ? I2C_MEMADD_SIZE_16BIT
                                    : I2C_MEMADD_SIZE_8BIT;

    return HAL_I2C_Mem_Read(tools->i2c, (uint16_t)(address << 1), memAddr,
                            addrSize, buf, len, 200U);
}

HAL_StatusTypeDef i2cToolsEepromWrite(I2cTools *tools, uint8_t address,
                                      uint16_t memAddr, bool use16BitAddr,
                                      const uint8_t *data, uint16_t len)
{
    uint16_t addrSize = use16BitAddr ? I2C_MEMADD_SIZE_16BIT
                                    : I2C_MEMADD_SIZE_8BIT;
    HAL_StatusTypeDef status = HAL_I2C_Mem_Write(
        tools->i2c, (uint16_t)(address << 1), memAddr, addrSize,
        (uint8_t *)data, len, 200U);

    if (status == HAL_OK) {
        HAL_Delay(5); /* EEPROM нужно время на внутреннюю запись */
    }

    return status;
}

HAL_StatusTypeDef i2cToolsMuxSelect(I2cTools *tools, uint8_t muxAddress,
                                    uint8_t channelMask)
{
    return HAL_I2C_Master_Transmit(tools->i2c, (uint16_t)(muxAddress << 1),
                                   &channelMask, 1, MUX_TIMEOUT_MS);
}

uint16_t i2cToolsStressTest(I2cTools *tools, uint8_t address, uint8_t reg,
                            uint16_t count)
{
    uint16_t failures = 0;
    uint8_t value;

    for (uint16_t i = 0; i < count; i++) {
        if (i2cToolsReadReg(tools, address, reg, &value) != HAL_OK) {
            failures++;
        }
    }

    return failures;
}
