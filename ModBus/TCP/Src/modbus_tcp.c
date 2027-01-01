#include "modbus_tcp.h"

#include <string.h>

#define MBAP_HEADER_LEN 7U
#define FRAME_MAX_LEN   260U

/* Записать заголовок MBAP в начало буфера, вернуть его длину (всегда 7) */
static uint16_t buildHeader(uint8_t *frame, uint16_t transactionId,
                           uint8_t unitId, uint8_t pduLen)
{
    uint16_t length = (uint16_t)(pduLen + 1U); /* +1 - Unit ID */

    frame[0] = (uint8_t)(transactionId >> 8);
    frame[1] = (uint8_t)(transactionId & 0xFFU);
    frame[2] = 0x00U; /* protocol id - всегда 0 для Modbus */
    frame[3] = 0x00U;
    frame[4] = (uint8_t)(length >> 8);
    frame[5] = (uint8_t)(length & 0xFFU);
    frame[6] = unitId;

    return MBAP_HEADER_LEN;
}

/* Принять полный кадр (заголовок MBAP + PDU) с накоплением по частям -
   TCP может доставить данные несколькими пакетами. */
static ModbusTcpStatus receiveFrame(ModbusTcpMaster *master, uint8_t *buf,
                                    uint16_t *len, uint16_t maxLen,
                                    uint32_t timeoutMs)
{
    uint32_t start = HAL_GetTick();

    *len = 0;

    while (*len < MBAP_HEADER_LEN) {
        if (w5500TcpAvailable(master->eth, master->socket) > 0U) {
            uint16_t got = w5500TcpReceive(master->eth, master->socket,
                                          buf + *len,
                                          (uint16_t)(MBAP_HEADER_LEN - *len));
            *len = (uint16_t)(*len + got);
        }
        if ((uint32_t)(HAL_GetTick() - start) > timeoutMs) {
            return MODBUS_TCP_TIMEOUT;
        }
    }

    uint16_t mbapLen = (uint16_t)(((uint16_t)buf[4] << 8) | buf[5]);
    uint16_t total = (uint16_t)(6U + mbapLen);

    if (total > maxLen) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }

    while (*len < total) {
        if (w5500TcpAvailable(master->eth, master->socket) > 0U) {
            uint16_t got = w5500TcpReceive(master->eth, master->socket,
                                          buf + *len,
                                          (uint16_t)(total - *len));
            *len = (uint16_t)(*len + got);
        }
        if ((uint32_t)(HAL_GetTick() - start) > timeoutMs) {
            return MODBUS_TCP_TIMEOUT;
        }
    }

    return MODBUS_TCP_OK;
}

static ModbusTcpStatus checkEcho(ModbusTcpMaster *master, uint8_t unitId,
                                 uint8_t func, uint32_t timeoutMs,
                                 uint8_t *exceptionCode)
{
    uint8_t resp[16];
    uint16_t respLen;

    ModbusTcpStatus status = receiveFrame(master, resp, &respLen,
                                          sizeof(resp), timeoutMs);
    if (status != MODBUS_TCP_OK) {
        return status;
    }
    if (respLen < 9U) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }

    uint16_t gotTransId = (uint16_t)(((uint16_t)resp[0] << 8) | resp[1]);
    if (gotTransId != master->transactionId || resp[6] != unitId) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }
    if (resp[7] == (uint8_t)(func | 0x80U)) {
        if (exceptionCode != NULL) {
            *exceptionCode = resp[8];
        }
        return MODBUS_TCP_EXCEPTION;
    }

    return (resp[7] == func) ? MODBUS_TCP_OK : MODBUS_TCP_INVALID_RESPONSE;
}

static ModbusTcpStatus readRegisters(ModbusTcpMaster *master, uint8_t unitId,
                                     uint8_t func, uint16_t startReg,
                                     uint16_t count, uint16_t *values,
                                     uint32_t timeoutMs,
                                     uint8_t *exceptionCode)
{
    uint8_t frame[12];
    uint16_t hdrLen;

    if (count == 0U || count > 125U) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }
    if (!w5500TcpIsConnected(master->eth, master->socket)) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    master->transactionId++;
    hdrLen = buildHeader(frame, master->transactionId, unitId, 5U);
    frame[hdrLen + 0U] = func;
    frame[hdrLen + 1U] = (uint8_t)(startReg >> 8);
    frame[hdrLen + 2U] = (uint8_t)(startReg & 0xFFU);
    frame[hdrLen + 3U] = (uint8_t)(count >> 8);
    frame[hdrLen + 4U] = (uint8_t)(count & 0xFFU);

    if (!w5500TcpSend(master->eth, master->socket, frame,
                      (uint16_t)(hdrLen + 5U))) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    uint8_t resp[FRAME_MAX_LEN];
    uint16_t respLen;
    ModbusTcpStatus status = receiveFrame(master, resp, &respLen,
                                          sizeof(resp), timeoutMs);
    if (status != MODBUS_TCP_OK) {
        return status;
    }
    if (respLen < 9U) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }

    uint16_t gotTransId = (uint16_t)(((uint16_t)resp[0] << 8) | resp[1]);
    if (gotTransId != master->transactionId || resp[6] != unitId) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }
    if (resp[7] == (uint8_t)(func | 0x80U)) {
        if (exceptionCode != NULL) {
            *exceptionCode = resp[8];
        }
        return MODBUS_TCP_EXCEPTION;
    }
    if (resp[7] != func) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }

    uint8_t byteCount = resp[8];
    if (byteCount != (uint8_t)(count * 2U)
        || respLen != (uint16_t)(9U + byteCount)) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }

    for (uint16_t i = 0; i < count; i++) {
        values[i] = (uint16_t)(((uint16_t)resp[9U + i * 2U] << 8)
                              | resp[10U + i * 2U]);
    }

    return MODBUS_TCP_OK;
}

/* ---------- Мастер ---------- */

void modbusTcpMasterInit(ModbusTcpMaster *master, W5500 *eth, uint8_t socket)
{
    master->eth = eth;
    master->socket = socket;
    master->transactionId = 0;
}

ModbusTcpStatus modbusTcpConnect(ModbusTcpMaster *master,
                                 const uint8_t serverIp[4],
                                 uint16_t serverPort, uint16_t srcPort,
                                 uint32_t timeoutMs)
{
    W5500Status status = w5500TcpConnect(master->eth, master->socket,
                                         serverIp, serverPort, srcPort,
                                         timeoutMs);

    switch (status) {
    case W5500_OK:      return MODBUS_TCP_OK;
    case W5500_TIMEOUT: return MODBUS_TCP_TIMEOUT;
    default:            return MODBUS_TCP_NOT_CONNECTED;
    }
}

bool modbusTcpIsConnected(ModbusTcpMaster *master)
{
    return w5500TcpIsConnected(master->eth, master->socket);
}

void modbusTcpDisconnect(ModbusTcpMaster *master)
{
    w5500TcpClose(master->eth, master->socket);
}

ModbusTcpStatus modbusTcpReadHolding(ModbusTcpMaster *master, uint8_t unitId,
                                     uint16_t startReg, uint16_t count,
                                     uint16_t *values, uint32_t timeoutMs,
                                     uint8_t *exceptionCode)
{
    return readRegisters(master, unitId, 0x03U, startReg, count, values,
                         timeoutMs, exceptionCode);
}

ModbusTcpStatus modbusTcpReadInput(ModbusTcpMaster *master, uint8_t unitId,
                                   uint16_t startReg, uint16_t count,
                                   uint16_t *values, uint32_t timeoutMs,
                                   uint8_t *exceptionCode)
{
    return readRegisters(master, unitId, 0x04U, startReg, count, values,
                         timeoutMs, exceptionCode);
}

ModbusTcpStatus modbusTcpWriteSingle(ModbusTcpMaster *master, uint8_t unitId,
                                     uint16_t reg, uint16_t value,
                                     uint32_t timeoutMs,
                                     uint8_t *exceptionCode)
{
    uint8_t frame[12];
    uint16_t hdrLen;

    if (!w5500TcpIsConnected(master->eth, master->socket)) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    master->transactionId++;
    hdrLen = buildHeader(frame, master->transactionId, unitId, 5U);
    frame[hdrLen + 0U] = 0x06U;
    frame[hdrLen + 1U] = (uint8_t)(reg >> 8);
    frame[hdrLen + 2U] = (uint8_t)(reg & 0xFFU);
    frame[hdrLen + 3U] = (uint8_t)(value >> 8);
    frame[hdrLen + 4U] = (uint8_t)(value & 0xFFU);

    if (!w5500TcpSend(master->eth, master->socket, frame,
                      (uint16_t)(hdrLen + 5U))) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    return checkEcho(master, unitId, 0x06U, timeoutMs, exceptionCode);
}

ModbusTcpStatus modbusTcpWriteMultiple(ModbusTcpMaster *master, uint8_t unitId,
                                       uint16_t startReg,
                                       const uint16_t *values, uint16_t count,
                                       uint32_t timeoutMs,
                                       uint8_t *exceptionCode)
{
    uint8_t frame[7U + 6U + 123U * 2U];
    uint16_t hdrLen;
    uint8_t byteCount;

    if (count == 0U || count > 123U) {
        return MODBUS_TCP_INVALID_RESPONSE;
    }
    if (!w5500TcpIsConnected(master->eth, master->socket)) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    byteCount = (uint8_t)(count * 2U);

    master->transactionId++;
    hdrLen = buildHeader(frame, master->transactionId, unitId,
                        (uint8_t)(6U + byteCount));
    frame[hdrLen + 0U] = 0x10U;
    frame[hdrLen + 1U] = (uint8_t)(startReg >> 8);
    frame[hdrLen + 2U] = (uint8_t)(startReg & 0xFFU);
    frame[hdrLen + 3U] = (uint8_t)(count >> 8);
    frame[hdrLen + 4U] = (uint8_t)(count & 0xFFU);
    frame[hdrLen + 5U] = byteCount;
    for (uint16_t i = 0; i < count; i++) {
        frame[hdrLen + 6U + i * 2U] = (uint8_t)(values[i] >> 8);
        frame[hdrLen + 7U + i * 2U] = (uint8_t)(values[i] & 0xFFU);
    }

    uint16_t totalLen = (uint16_t)(hdrLen + 6U + byteCount);
    if (!w5500TcpSend(master->eth, master->socket, frame, totalLen)) {
        return MODBUS_TCP_NOT_CONNECTED;
    }

    return checkEcho(master, unitId, 0x10U, timeoutMs, exceptionCode);
}

/* ---------- Слейв ---------- */

void modbusTcpSlaveInit(ModbusTcpSlave *slave, W5500 *eth, uint8_t socket,
                        uint16_t port, uint8_t unitId,
                        uint16_t *holdingRegs, uint16_t holdingCount)
{
    slave->eth = eth;
    slave->socket = socket;
    slave->port = port;
    slave->unitId = unitId;
    slave->holdingRegs = holdingRegs;
    slave->holdingCount = holdingCount;

    w5500TcpListen(eth, socket, port);
}

bool modbusTcpSlavePoll(ModbusTcpSlave *slave)
{
    W5500SocketState state = w5500TcpState(slave->eth, slave->socket);

    if (state == W5500_SOCK_CLOSED) {
        w5500TcpListen(slave->eth, slave->socket, slave->port);
        return false;
    }
    if (state == W5500_SOCK_CLOSE_WAIT) {
        w5500TcpClose(slave->eth, slave->socket);
        return false;
    }
    if (state != W5500_SOCK_ESTABLISHED) {
        return false; /* ждём подключения мастера */
    }
    if (w5500TcpAvailable(slave->eth, slave->socket) < MBAP_HEADER_LEN) {
        return false; /* запроса ещё нет целиком */
    }

    uint8_t frame[FRAME_MAX_LEN];
    uint8_t header[MBAP_HEADER_LEN];

    if (w5500TcpReceive(slave->eth, slave->socket, header, MBAP_HEADER_LEN)
        != MBAP_HEADER_LEN) {
        return false;
    }
    memcpy(frame, header, MBAP_HEADER_LEN);

    uint16_t mbapLen = (uint16_t)(((uint16_t)header[4] << 8) | header[5]);
    if (mbapLen < 1U || (uint16_t)(6U + mbapLen) > sizeof(frame)) {
        return false; /* кадр повреждён или слишком велик */
    }
    uint16_t pduLen = (uint16_t)(mbapLen - 1U);

    /* короткое ожидание остатка запроса, если он ещё не весь пришёл */
    uint32_t start = HAL_GetTick();
    uint16_t got = 0;
    while (got < pduLen && (uint32_t)(HAL_GetTick() - start) < 50U) {
        if (w5500TcpAvailable(slave->eth, slave->socket) > 0U) {
            got = (uint16_t)(got + w5500TcpReceive(
                slave->eth, slave->socket, &frame[MBAP_HEADER_LEN + got],
                (uint16_t)(pduLen - got)));
        }
    }
    if (got != pduLen) {
        return false; /* не дождались остаток запроса */
    }

    uint8_t unitId = header[6];
    uint8_t func = frame[7];
    uint8_t resp[FRAME_MAX_LEN];
    uint16_t pduRespLen = 0;

    switch (func) {
    case 0x03U: { /* чтение Holding-регистров */
        uint16_t startReg = (uint16_t)(((uint16_t)frame[8] << 8) | frame[9]);
        uint16_t count = (uint16_t)(((uint16_t)frame[10] << 8) | frame[11]);

        if (count == 0U || count > 125U
            || (uint32_t)startReg + count > slave->holdingCount) {
            resp[7] = (uint8_t)(func | 0x80U);
            resp[8] = 0x02U; /* неверный адрес данных */
            pduRespLen = 2U;
        } else {
            resp[7] = func;
            resp[8] = (uint8_t)(count * 2U);
            for (uint16_t i = 0; i < count; i++) {
                resp[9U + i * 2U] =
                    (uint8_t)(slave->holdingRegs[startReg + i] >> 8);
                resp[10U + i * 2U] =
                    (uint8_t)(slave->holdingRegs[startReg + i] & 0xFFU);
            }
            pduRespLen = (uint16_t)(2U + count * 2U);
        }
        break;
    }
    case 0x06U: { /* запись одного регистра */
        uint16_t reg = (uint16_t)(((uint16_t)frame[8] << 8) | frame[9]);
        uint16_t value = (uint16_t)(((uint16_t)frame[10] << 8) | frame[11]);

        if (reg >= slave->holdingCount) {
            resp[7] = (uint8_t)(func | 0x80U);
            resp[8] = 0x02U;
            pduRespLen = 2U;
        } else {
            slave->holdingRegs[reg] = value;
            memcpy(&resp[7], &frame[7], 5U); /* ответ - эхо запроса */
            pduRespLen = 5U;
        }
        break;
    }
    case 0x10U: { /* запись нескольких регистров */
        uint16_t startReg = (uint16_t)(((uint16_t)frame[8] << 8) | frame[9]);
        uint16_t count = (uint16_t)(((uint16_t)frame[10] << 8) | frame[11]);
        uint8_t byteCount = frame[12];

        if (count == 0U || count > 123U || byteCount != (uint8_t)(count * 2U)
            || (uint32_t)startReg + count > slave->holdingCount) {
            resp[7] = (uint8_t)(func | 0x80U);
            resp[8] = 0x02U;
            pduRespLen = 2U;
        } else {
            for (uint16_t i = 0; i < count; i++) {
                slave->holdingRegs[startReg + i] = (uint16_t)(
                    ((uint16_t)frame[13U + i * 2U] << 8)
                    | frame[14U + i * 2U]);
            }
            memcpy(&resp[7], &frame[7], 5U); /* эхо: func+start+count */
            pduRespLen = 5U;
        }
        break;
    }
    default:
        resp[7] = (uint8_t)(func | 0x80U);
        resp[8] = 0x01U; /* неизвестная функция */
        pduRespLen = 2U;
        break;
    }

    (void)buildHeader(resp, (uint16_t)(((uint16_t)header[0] << 8) | header[1]),
                      unitId, (uint8_t)pduRespLen);
    w5500TcpSend(slave->eth, slave->socket, resp,
                (uint16_t)(MBAP_HEADER_LEN + pduRespLen));

    return true;
}
