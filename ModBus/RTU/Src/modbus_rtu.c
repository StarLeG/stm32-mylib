#include "modbus_rtu.h"

#include <string.h>

/* ---------- Внутренние помощники ---------- */

/* CRC16 Modbus (полином 0xA001, младший байт результата передаётся первым) */
static uint16_t crc16(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;

    for (uint16_t i = 0; i < len; i++) {
        crc = (uint16_t)(crc ^ data[i]);
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 1U) {
                crc = (uint16_t)((crc >> 1) ^ 0xA001U);
            } else {
                crc = (uint16_t)(crc >> 1);
            }
        }
    }

    return crc;
}

/* Передать кадр, управляя DE/RE. Дожидается полного выхода бит на линию
   (флаг TC), прежде чем переключить переходник обратно на приём. */
static void sendFrame(ModbusBus *bus, const uint8_t *data, uint16_t len)
{
    __HAL_UART_CLEAR_FLAG(bus->huart, UART_FLAG_TC);
    HAL_GPIO_WritePin(bus->dePort, bus->dePin, GPIO_PIN_SET);
    HAL_UART_Transmit(bus->huart, (uint8_t *)data, len, 100);
    while (__HAL_UART_GET_FLAG(bus->huart, UART_FLAG_TC) == RESET) {
        /* ждём, пока последний байт полностью выйдет из линии */
    }
    HAL_GPIO_WritePin(bus->dePort, bus->dePin, GPIO_PIN_RESET);
}

/* Добавить CRC в конец кадра, вернуть полную длину кадра */
static uint16_t appendCrc(uint8_t *frame, uint16_t len)
{
    uint16_t crc = crc16(frame, len);

    frame[len] = (uint8_t)(crc & 0xFFU);
    frame[len + 1U] = (uint8_t)(crc >> 8);

    return (uint16_t)(len + 2U);
}

/* Проверить CRC принятого кадра */
static bool crcValid(const uint8_t *frame, uint16_t len)
{
    if (len < 4U) {
        return false;
    }

    uint16_t got = (uint16_t)frame[len - 2U] | (uint16_t)(frame[len - 1U] << 8);

    return crc16(frame, (uint16_t)(len - 2U)) == got;
}

static void buildException(uint8_t *resp, uint8_t addr, uint8_t func,
                           uint8_t code, uint16_t *respLen)
{
    resp[0] = addr;
    resp[1] = (uint8_t)(func | 0x80U);
    resp[2] = code;
    *respLen = 3U;
}

/*
    Принять ответ мастера: читаем байты, пока они идут, и останавливаемся
    после паузы MODBUS_FRAME_GAP_MS - так кадр не нужно разбирать заранее,
    чтобы понять его длину.
*/
static ModbusStatus receiveFrame(ModbusBus *bus, uint8_t *buf, uint16_t *len,
                                 uint16_t maxLen, uint32_t timeoutMs)
{
    uint32_t start = HAL_GetTick();
    uint32_t lastByte = start;

    *len = 0;

    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t byte;

        if (HAL_UART_Receive(bus->huart, &byte, 1, 2) == HAL_OK) {
            if (*len < maxLen) {
                buf[(*len)++] = byte;
            }
            lastByte = HAL_GetTick();
        } else if (*len > 0U
                   && (uint32_t)(HAL_GetTick() - lastByte) >= MODBUS_FRAME_GAP_MS) {
            break; /* пауза после последнего байта - кадр закончился */
        }
    }

    return (*len >= 4U) ? MODBUS_OK : MODBUS_TIMEOUT;
}

/* Общая часть чтения регистров (0x03 Holding и 0x04 Input) */
static ModbusStatus readRegisters(ModbusBus *bus, uint8_t slaveAddr,
                                  uint8_t func, uint16_t startReg,
                                  uint16_t count, uint16_t *values,
                                  uint32_t timeoutMs, uint8_t *exceptionCode)
{
    uint8_t req[8];
    uint8_t resp[MODBUS_RTU_MAX_FRAME];
    uint16_t respLen = 0;
    uint16_t reqLen;

    if (count == 0U || count > 125U) {
        return MODBUS_INVALID_RESPONSE;
    }

    req[0] = slaveAddr;
    req[1] = func;
    req[2] = (uint8_t)(startReg >> 8);
    req[3] = (uint8_t)(startReg & 0xFFU);
    req[4] = (uint8_t)(count >> 8);
    req[5] = (uint8_t)(count & 0xFFU);
    reqLen = appendCrc(req, 6U);

    sendFrame(bus, req, reqLen);

    if (slaveAddr == 0U) {
        return MODBUS_OK; /* широковещательный запрос ответа не ждёт */
    }

    ModbusStatus status = receiveFrame(bus, resp, &respLen, sizeof(resp),
                                       timeoutMs);
    if (status != MODBUS_OK) {
        return status;
    }
    if (!crcValid(resp, respLen)) {
        return MODBUS_CRC_ERROR;
    }
    if (resp[0] != slaveAddr) {
        return MODBUS_INVALID_RESPONSE;
    }
    if (resp[1] == (uint8_t)(func | 0x80U)) {
        if (exceptionCode != NULL) {
            *exceptionCode = resp[2];
        }
        return MODBUS_EXCEPTION;
    }
    if (resp[1] != func) {
        return MODBUS_INVALID_RESPONSE;
    }

    uint8_t byteCount = resp[2];
    if (byteCount != (uint8_t)(count * 2U)
        || respLen != (uint16_t)(3U + byteCount + 2U)) {
        return MODBUS_INVALID_RESPONSE;
    }

    for (uint16_t i = 0; i < count; i++) {
        values[i] = (uint16_t)((uint16_t)resp[3U + i * 2U] << 8)
                  | resp[4U + i * 2U];
    }

    return MODBUS_OK;
}

/* Общая проверка короткого ответа-эха (на запись 0x06 и 0x10) */
static ModbusStatus checkEchoResponse(ModbusBus *bus, uint8_t slaveAddr,
                                      uint8_t func, uint32_t timeoutMs,
                                      uint8_t *exceptionCode)
{
    uint8_t resp[8];
    uint16_t respLen = 0;

    if (slaveAddr == 0U) {
        return MODBUS_OK;
    }

    ModbusStatus status = receiveFrame(bus, resp, &respLen, sizeof(resp),
                                       timeoutMs);
    if (status != MODBUS_OK) {
        return status;
    }
    if (!crcValid(resp, respLen)) {
        return MODBUS_CRC_ERROR;
    }
    if (resp[0] != slaveAddr) {
        return MODBUS_INVALID_RESPONSE;
    }
    if (resp[1] == (uint8_t)(func | 0x80U)) {
        if (exceptionCode != NULL) {
            *exceptionCode = resp[2];
        }
        return MODBUS_EXCEPTION;
    }

    return (resp[1] == func) ? MODBUS_OK : MODBUS_INVALID_RESPONSE;
}

/* ---------- Общее ---------- */

void modbusBusInit(ModbusBus *bus, UART_HandleTypeDef *huart,
                   GPIO_TypeDef *dePort, uint16_t dePin)
{
    bus->huart = huart;
    bus->dePort = dePort;
    bus->dePin = dePin;

    HAL_GPIO_WritePin(dePort, dePin, GPIO_PIN_RESET); /* по умолчанию приём */
}

/* ---------- Мастер ---------- */

ModbusStatus modbusMasterReadHolding(ModbusBus *bus, uint8_t slaveAddr,
                                     uint16_t startReg, uint16_t count,
                                     uint16_t *values, uint32_t timeoutMs,
                                     uint8_t *exceptionCode)
{
    return readRegisters(bus, slaveAddr, 0x03U, startReg, count, values,
                         timeoutMs, exceptionCode);
}

ModbusStatus modbusMasterReadInput(ModbusBus *bus, uint8_t slaveAddr,
                                   uint16_t startReg, uint16_t count,
                                   uint16_t *values, uint32_t timeoutMs,
                                   uint8_t *exceptionCode)
{
    return readRegisters(bus, slaveAddr, 0x04U, startReg, count, values,
                         timeoutMs, exceptionCode);
}

ModbusStatus modbusMasterWriteSingle(ModbusBus *bus, uint8_t slaveAddr,
                                     uint16_t reg, uint16_t value,
                                     uint32_t timeoutMs, uint8_t *exceptionCode)
{
    uint8_t req[8];
    uint16_t reqLen;

    req[0] = slaveAddr;
    req[1] = 0x06U;
    req[2] = (uint8_t)(reg >> 8);
    req[3] = (uint8_t)(reg & 0xFFU);
    req[4] = (uint8_t)(value >> 8);
    req[5] = (uint8_t)(value & 0xFFU);
    reqLen = appendCrc(req, 6U);

    sendFrame(bus, req, reqLen);

    return checkEchoResponse(bus, slaveAddr, 0x06U, timeoutMs, exceptionCode);
}

ModbusStatus modbusMasterWriteMultiple(ModbusBus *bus, uint8_t slaveAddr,
                                       uint16_t startReg,
                                       const uint16_t *values, uint16_t count,
                                       uint32_t timeoutMs,
                                       uint8_t *exceptionCode)
{
    uint8_t req[7U + 123U * 2U + 2U];
    uint16_t reqLen;
    uint8_t byteCount;

    if (count == 0U || count > 123U) {
        return MODBUS_INVALID_RESPONSE;
    }
    byteCount = (uint8_t)(count * 2U);

    req[0] = slaveAddr;
    req[1] = 0x10U;
    req[2] = (uint8_t)(startReg >> 8);
    req[3] = (uint8_t)(startReg & 0xFFU);
    req[4] = (uint8_t)(count >> 8);
    req[5] = (uint8_t)(count & 0xFFU);
    req[6] = byteCount;
    for (uint16_t i = 0; i < count; i++) {
        req[7U + i * 2U] = (uint8_t)(values[i] >> 8);
        req[8U + i * 2U] = (uint8_t)(values[i] & 0xFFU);
    }
    reqLen = appendCrc(req, (uint16_t)(7U + byteCount));

    sendFrame(bus, req, reqLen);

    return checkEchoResponse(bus, slaveAddr, 0x10U, timeoutMs, exceptionCode);
}

/* ---------- Слейв ---------- */

void modbusSlaveInit(ModbusSlave *slave, UART_HandleTypeDef *huart,
                     GPIO_TypeDef *dePort, uint16_t dePin, uint8_t address,
                     uint16_t *holdingRegs, uint16_t holdingCount)
{
    modbusBusInit(&slave->bus, huart, dePort, dePin);
    slave->address = address;
    slave->holdingRegs = holdingRegs;
    slave->holdingCount = holdingCount;
    slave->rxLen = 0;
    slave->frameReady = false;

    HAL_UART_Receive_IT(huart, &slave->rxByte, 1); /* запускаем приём */
}

void modbusSlaveOnRxByte(ModbusSlave *slave)
{
    if (slave->rxLen < MODBUS_RTU_MAX_FRAME) {
        slave->rxBuf[slave->rxLen++] = slave->rxByte;
    }
    slave->lastByteTick = HAL_GetTick();

    HAL_UART_Receive_IT(slave->bus.huart, &slave->rxByte, 1); /* ждём следующий байт */
}

void modbusSlaveTick(ModbusSlave *slave)
{
    if (slave->rxLen > 0U && !slave->frameReady
        && (uint32_t)(HAL_GetTick() - slave->lastByteTick) >= MODBUS_FRAME_GAP_MS) {
        slave->frameReady = true; /* пауза в линии - кадр закончился */
    }
}

bool modbusSlavePoll(ModbusSlave *slave)
{
    if (!slave->frameReady) {
        return false;
    }

    uint8_t frame[MODBUS_RTU_MAX_FRAME];
    uint16_t len = slave->rxLen;

    memcpy(frame, slave->rxBuf, len);

    /* сразу освобождаем приём для следующего кадра */
    __disable_irq();
    slave->rxLen = 0;
    slave->frameReady = false;
    __enable_irq();

    if (!crcValid(frame, len)) {
        return false; /* короткий или повреждённый кадр - игнорируем */
    }

    uint8_t addr = frame[0];
    if (addr != slave->address && addr != 0U) {
        return false; /* запрос не для этого устройства */
    }

    uint8_t func = frame[1];
    uint8_t resp[MODBUS_RTU_MAX_FRAME];
    uint16_t respLen = 0;

    switch (func) {
    case 0x03U: { /* чтение Holding-регистров */
        uint16_t startReg = (uint16_t)((uint16_t)frame[2] << 8) | frame[3];
        uint16_t count = (uint16_t)((uint16_t)frame[4] << 8) | frame[5];

        if (count == 0U || count > 125U
            || (uint32_t)startReg + count > slave->holdingCount) {
            buildException(resp, addr, func, 0x02U, &respLen);
        } else {
            resp[0] = addr;
            resp[1] = func;
            resp[2] = (uint8_t)(count * 2U);
            for (uint16_t i = 0; i < count; i++) {
                resp[3U + i * 2U] =
                    (uint8_t)(slave->holdingRegs[startReg + i] >> 8);
                resp[4U + i * 2U] =
                    (uint8_t)(slave->holdingRegs[startReg + i] & 0xFFU);
            }
            respLen = (uint16_t)(3U + count * 2U);
        }
        break;
    }
    case 0x06U: { /* запись одного регистра */
        uint16_t reg = (uint16_t)((uint16_t)frame[2] << 8) | frame[3];
        uint16_t value = (uint16_t)((uint16_t)frame[4] << 8) | frame[5];

        if (reg >= slave->holdingCount) {
            buildException(resp, addr, func, 0x02U, &respLen);
        } else {
            slave->holdingRegs[reg] = value;
            memcpy(resp, frame, 6U); /* ответ - эхо запроса */
            respLen = 6U;
        }
        break;
    }
    case 0x10U: { /* запись нескольких регистров */
        uint16_t startReg = (uint16_t)((uint16_t)frame[2] << 8) | frame[3];
        uint16_t count = (uint16_t)((uint16_t)frame[4] << 8) | frame[5];
        uint8_t byteCount = frame[6];

        if (count == 0U || count > 123U || byteCount != (uint8_t)(count * 2U)
            || (uint32_t)startReg + count > slave->holdingCount) {
            buildException(resp, addr, func, 0x02U, &respLen);
        } else {
            for (uint16_t i = 0; i < count; i++) {
                slave->holdingRegs[startReg + i] =
                    (uint16_t)((uint16_t)frame[7U + i * 2U] << 8)
                    | frame[8U + i * 2U];
            }
            memcpy(resp, frame, 6U);
            respLen = 6U;
        }
        break;
    }
    default:
        buildException(resp, addr, func, 0x01U, &respLen); /* неизвестная функция */
        break;
    }

    if (addr == 0U) {
        return true; /* широковещательный запрос - ответ не отправляется */
    }

    respLen = appendCrc(resp, respLen);
    sendFrame(&slave->bus, resp, respLen);

    return true;
}
