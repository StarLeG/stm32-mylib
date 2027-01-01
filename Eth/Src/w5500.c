#include "w5500.h"

/* Адреса регистров общего блока (datasheet W5500, раздел Register) */
#define REG_MR      0x0000U /* Mode Register */
#define REG_GAR     0x0001U /* Gateway Address */
#define REG_SUBR    0x0005U /* Subnet Mask */
#define REG_SHAR    0x0009U /* Source MAC */
#define REG_SIPR    0x000FU /* Source IP */
#define REG_PHYCFGR 0x002EU /* физический слой, бит 0 - линк есть/нет */

/* Адреса регистров сокета (смещение внутри блока регистров сокета) */
#define REG_SN_MR      0x0000U
#define REG_SN_CR      0x0001U
#define REG_SN_IR      0x0002U
#define REG_SN_SR      0x0003U
#define REG_SN_PORT    0x0004U
#define REG_SN_DIPR    0x000CU
#define REG_SN_DPORT   0x0010U
#define REG_SN_TX_FSR  0x0020U
#define REG_SN_TX_WR   0x0024U
#define REG_SN_RX_RSR  0x0026U
#define REG_SN_RX_RD   0x0028U

/* Команды Sn_CR */
#define CMD_OPEN    0x01U
#define CMD_LISTEN  0x02U
#define CMD_CONNECT 0x04U
#define CMD_DISCON  0x08U
#define CMD_CLOSE   0x10U
#define CMD_SEND    0x20U
#define CMD_RECV    0x40U

/* Значения Sn_SR */
#define SR_CLOSED      0x00U
#define SR_INIT        0x13U
#define SR_LISTEN      0x14U
#define SR_ESTABLISHED 0x17U
#define SR_CLOSE_WAIT  0x1CU

/* Размер TX/RX буфера одного сокета при настройках по умолчанию (2 КБ) */
#define BUF_SIZE 2048U
#define BUF_MASK (BUF_SIZE - 1U)

#define SPI_TIMEOUT_MS 50U

/* Номер блока в управляющем байте SPI-кадра (см. datasheet, SPI Frame) */
#define BLOCK_COMMON(n)      ((void)(n), 0x00U)
#define BLOCK_SOCKET_REG(n)  (uint8_t)(1U + 4U * (n))
#define BLOCK_SOCKET_TX(n)   (uint8_t)(2U + 4U * (n))
#define BLOCK_SOCKET_RX(n)   (uint8_t)(3U + 4U * (n))

static void select(W5500 *eth, bool active)
{
    HAL_GPIO_WritePin(eth->csPort, eth->csPin,
                      active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void writeBurst(W5500 *eth, uint16_t addr, uint8_t block,
                       const uint8_t *data, uint16_t len)
{
    uint8_t header[3] = { (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFU),
                          (uint8_t)((block << 3) | 0x04U) };

    select(eth, true);
    HAL_SPI_Transmit(eth->spi, header, 3, SPI_TIMEOUT_MS);
    HAL_SPI_Transmit(eth->spi, (uint8_t *)data, len, SPI_TIMEOUT_MS);
    select(eth, false);
}

static void readBurst(W5500 *eth, uint16_t addr, uint8_t block,
                      uint8_t *data, uint16_t len)
{
    uint8_t header[3] = { (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFU),
                          (uint8_t)(block << 3) };

    select(eth, true);
    HAL_SPI_Transmit(eth->spi, header, 3, SPI_TIMEOUT_MS);
    HAL_SPI_Receive(eth->spi, data, len, SPI_TIMEOUT_MS);
    select(eth, false);
}

static void writeReg8(W5500 *eth, uint16_t addr, uint8_t block, uint8_t value)
{
    writeBurst(eth, addr, block, &value, 1);
}

static uint8_t readReg8(W5500 *eth, uint16_t addr, uint8_t block)
{
    uint8_t value;

    readBurst(eth, addr, block, &value, 1);
    return value;
}

static void writeReg16(W5500 *eth, uint16_t addr, uint8_t block, uint16_t value)
{
    uint8_t buf[2] = { (uint8_t)(value >> 8), (uint8_t)(value & 0xFFU) };

    writeBurst(eth, addr, block, buf, 2);
}

static uint16_t readReg16(W5500 *eth, uint16_t addr, uint8_t block)
{
    uint8_t buf[2];

    readBurst(eth, addr, block, buf, 2);
    return (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
}

/* Выполнить команду сокета и дождаться, пока регистр команды обнулится
   (чип сам сбрасывает его после исполнения). С таймаутом на всякий случай -
   некоторые команды к уже закрытому сокету не исполняются вовсе. */
static void sendCommand(W5500 *eth, uint8_t socket, uint8_t cmd)
{
    uint32_t start = HAL_GetTick();

    writeReg8(eth, REG_SN_CR, BLOCK_SOCKET_REG(socket), cmd);
    while (readReg8(eth, REG_SN_CR, BLOCK_SOCKET_REG(socket)) != 0U) {
        if ((uint32_t)(HAL_GetTick() - start) > 100U) {
            break;
        }
    }
}

void w5500Init(W5500 *eth, SPI_HandleTypeDef *spi,
              GPIO_TypeDef *csPort, uint16_t csPin,
              GPIO_TypeDef *rstPort, uint16_t rstPin)
{
    eth->spi = spi;
    eth->csPort = csPort;
    eth->csPin = csPin;
    eth->rstPort = rstPort;
    eth->rstPin = rstPin;

    select(eth, false);

    HAL_GPIO_WritePin(rstPort, rstPin, GPIO_PIN_RESET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(rstPort, rstPin, GPIO_PIN_SET);
    HAL_Delay(2); /* минимум по datasheet перед обращением по SPI */

    writeReg8(eth, REG_MR, BLOCK_COMMON(0), 0x80U); /* программный сброс */
    HAL_Delay(2);
}

void w5500ConfigNetwork(W5500 *eth, const uint8_t mac[6], const uint8_t ip[4],
                        const uint8_t mask[4], const uint8_t gateway[4])
{
    writeBurst(eth, REG_SHAR, BLOCK_COMMON(0), mac, 6);
    writeBurst(eth, REG_SIPR, BLOCK_COMMON(0), ip, 4);
    writeBurst(eth, REG_SUBR, BLOCK_COMMON(0), mask, 4);
    writeBurst(eth, REG_GAR, BLOCK_COMMON(0), gateway, 4);
}

bool w5500LinkUp(W5500 *eth)
{
    return (readReg8(eth, REG_PHYCFGR, BLOCK_COMMON(0)) & 0x01U) != 0U;
}

W5500Status w5500TcpConnect(W5500 *eth, uint8_t socket, const uint8_t destIp[4],
                            uint16_t destPort, uint16_t srcPort,
                            uint32_t timeoutMs)
{
    w5500TcpClose(eth, socket); /* сбросить прежнее состояние сокета */

    writeReg8(eth, REG_SN_MR, BLOCK_SOCKET_REG(socket), 0x01U); /* режим TCP */
    writeReg16(eth, REG_SN_PORT, BLOCK_SOCKET_REG(socket), srcPort);
    sendCommand(eth, socket, CMD_OPEN);

    if (readReg8(eth, REG_SN_SR, BLOCK_SOCKET_REG(socket)) != SR_INIT) {
        return W5500_ERROR;
    }

    writeBurst(eth, REG_SN_DIPR, BLOCK_SOCKET_REG(socket), destIp, 4);
    writeReg16(eth, REG_SN_DPORT, BLOCK_SOCKET_REG(socket), destPort);
    sendCommand(eth, socket, CMD_CONNECT);

    uint32_t start = HAL_GetTick();
    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t status = readReg8(eth, REG_SN_SR, BLOCK_SOCKET_REG(socket));

        if (status == SR_ESTABLISHED) {
            return W5500_OK;
        }
        if (status == SR_CLOSED) {
            return W5500_ERROR;
        }
    }

    w5500TcpClose(eth, socket);
    return W5500_TIMEOUT;
}

W5500Status w5500TcpListen(W5500 *eth, uint8_t socket, uint16_t port)
{
    w5500TcpClose(eth, socket);

    writeReg8(eth, REG_SN_MR, BLOCK_SOCKET_REG(socket), 0x01U);
    writeReg16(eth, REG_SN_PORT, BLOCK_SOCKET_REG(socket), port);
    sendCommand(eth, socket, CMD_OPEN);

    if (readReg8(eth, REG_SN_SR, BLOCK_SOCKET_REG(socket)) != SR_INIT) {
        return W5500_ERROR;
    }

    sendCommand(eth, socket, CMD_LISTEN);
    return W5500_OK;
}

W5500SocketState w5500TcpState(W5500 *eth, uint8_t socket)
{
    switch (readReg8(eth, REG_SN_SR, BLOCK_SOCKET_REG(socket))) {
    case SR_CLOSED:      return W5500_SOCK_CLOSED;
    case SR_LISTEN:      return W5500_SOCK_LISTEN;
    case SR_ESTABLISHED: return W5500_SOCK_ESTABLISHED;
    case SR_CLOSE_WAIT:  return W5500_SOCK_CLOSE_WAIT;
    default:             return W5500_SOCK_OTHER;
    }
}

bool w5500TcpIsConnected(W5500 *eth, uint8_t socket)
{
    return w5500TcpState(eth, socket) == W5500_SOCK_ESTABLISHED;
}

uint16_t w5500TcpAvailable(W5500 *eth, uint8_t socket)
{
    return readReg16(eth, REG_SN_RX_RSR, BLOCK_SOCKET_REG(socket));
}

uint16_t w5500TcpReceive(W5500 *eth, uint8_t socket, uint8_t *buf,
                         uint16_t maxLen)
{
    uint16_t avail = w5500TcpAvailable(eth, socket);

    if (avail == 0U) {
        return 0;
    }

    uint16_t len = (avail < maxLen) ? avail : maxLen;
    uint16_t rxRd = readReg16(eth, REG_SN_RX_RD, BLOCK_SOCKET_REG(socket));
    uint16_t offset = (uint16_t)(rxRd & BUF_MASK);

    if ((uint32_t)offset + len <= BUF_SIZE) {
        readBurst(eth, offset, BLOCK_SOCKET_RX(socket), buf, len);
    } else {
        uint16_t firstPart = (uint16_t)(BUF_SIZE - offset);

        readBurst(eth, offset, BLOCK_SOCKET_RX(socket), buf, firstPart);
        readBurst(eth, 0, BLOCK_SOCKET_RX(socket), buf + firstPart,
                 (uint16_t)(len - firstPart));
    }

    writeReg16(eth, REG_SN_RX_RD, BLOCK_SOCKET_REG(socket),
              (uint16_t)(rxRd + len));
    sendCommand(eth, socket, CMD_RECV);

    return len;
}

bool w5500TcpSend(W5500 *eth, uint8_t socket, const uint8_t *data, uint16_t len)
{
    uint16_t freeSize = readReg16(eth, REG_SN_TX_FSR, BLOCK_SOCKET_REG(socket));

    if (freeSize < len) {
        return false; /* буфер отправки переполнен, уменьшите размер пакета */
    }

    uint16_t txWr = readReg16(eth, REG_SN_TX_WR, BLOCK_SOCKET_REG(socket));
    uint16_t offset = (uint16_t)(txWr & BUF_MASK);

    if ((uint32_t)offset + len <= BUF_SIZE) {
        writeBurst(eth, offset, BLOCK_SOCKET_TX(socket), data, len);
    } else {
        uint16_t firstPart = (uint16_t)(BUF_SIZE - offset);

        writeBurst(eth, offset, BLOCK_SOCKET_TX(socket), data, firstPart);
        writeBurst(eth, 0, BLOCK_SOCKET_TX(socket), data + firstPart,
                  (uint16_t)(len - firstPart));
    }

    writeReg16(eth, REG_SN_TX_WR, BLOCK_SOCKET_REG(socket),
              (uint16_t)(txWr + len));
    sendCommand(eth, socket, CMD_SEND);

    return true;
}

void w5500TcpClose(W5500 *eth, uint8_t socket)
{
    sendCommand(eth, socket, CMD_DISCON);
    sendCommand(eth, socket, CMD_CLOSE);
    writeReg8(eth, REG_SN_IR, BLOCK_SOCKET_REG(socket), 0xFFU); /* сброс флагов */
}
