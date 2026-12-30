#include "w25q.h"

/* ======================== Внутренние вспомогательные функции ======================== */

static inline void cs_low(W25Q_Handle *dev)
{
    HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_RESET);
}

static inline void cs_high(W25Q_Handle *dev)
{
    HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_SET);
}

static W25Q_Status spi_tx(W25Q_Handle *dev, const uint8_t *data, uint16_t len)
{
    if (HAL_SPI_Transmit(dev->hspi, (uint8_t *)data, len, HAL_MAX_DELAY) != HAL_OK)
        return W25Q_ERR_SPI;
    return W25Q_OK;
}

static W25Q_Status spi_rx(W25Q_Handle *dev, uint8_t *data, uint16_t len)
{
    if (HAL_SPI_Receive(dev->hspi, data, len, HAL_MAX_DELAY) != HAL_OK)
        return W25Q_ERR_SPI;
    return W25Q_OK;
}

static W25Q_Status spi_txrx(W25Q_Handle *dev, const uint8_t *tx,
                            uint8_t *rx, uint16_t len)
{
    if (HAL_SPI_TransmitReceive(dev->hspi, (uint8_t *)tx, rx, len, HAL_MAX_DELAY) != HAL_OK)
        return W25Q_ERR_SPI;
    return W25Q_OK;
}

/* Отправка команды с CS и опциональным приёмом ответа */
static W25Q_Status command(W25Q_Handle *dev, uint8_t cmd,
                           const uint8_t *tx, uint8_t *rx, uint16_t len)
{
    W25Q_Status st;
    cs_low(dev);
    st = spi_tx(dev, &cmd, 1);
    if (st != W25Q_OK) { cs_high(dev); return st; }

    if (rx && tx)       st = spi_txrx(dev, tx, rx, len);
    else if (rx && !tx) st = spi_rx(dev, rx, len);
    else if (tx && !rx) st = spi_tx(dev, tx, len);

    cs_high(dev);
    return st;
}

/* Отправка команды с 24-битным адресом (для erase/read/program) */
static W25Q_Status command_addr(W25Q_Handle *dev, uint8_t cmd, uint32_t addr)
{
    uint8_t hdr[4] = {
        cmd,
        (uint8_t)((addr >> 16) & 0xFF),
        (uint8_t)((addr >> 8)  & 0xFF),
        (uint8_t)(addr & 0xFF)
    };
    cs_low(dev);
    W25Q_Status st = spi_tx(dev, hdr, 4);
    cs_high(dev);
    return st;
}

/* ======================== Реализация API ======================== */

W25Q_Status W25Q_Init(W25Q_Handle *dev,
                      SPI_HandleTypeDef *hspi,
                      GPIO_TypeDef *cs_port,
                      uint16_t cs_pin)
{
    if (!dev || !hspi || !cs_port) return W25Q_ERR_PARAM;

    dev->hspi   = hspi;
    dev->cs_port = cs_port;
    dev->cs_pin  = cs_pin;
    dev->capacity = 0;
    dev->initialized = false;

    /* CS должен быть в высоком уровне по умолчанию */
    cs_high(dev);
    HAL_Delay(1);

    uint8_t id[3];
    W25Q_Status st = W25Q_ReadJEDECID(dev, id);
    if (st != W25Q_OK) return st;

    /* Проверка Manufacturer ID Winbond = 0xEF */
    if (id[0] != 0xEF) return W25Q_ERR_ID;

    /* Определение ёмкости по третьему байту JEDEC ID.
       Для W25Qxx: 0x16 = 16Mbit (2MB), 0x17 = 64Mbit (8MB), 0x18 = 128Mbit (16MB) и т.д.
       Формула: capacity = 1 << (id[2] - 0x10 + 3) байт?  Удобнее таблицей. */
    switch (id[2]) {
        case 0x14: dev->capacity = 1U * 1024 * 1024;  break; // 8 Mbit
        case 0x15: dev->capacity = 2U * 1024 * 1024;  break; // 16 Mbit
        case 0x16: dev->capacity = 4U * 1024 * 1024;  break; // 32 Mbit
        case 0x17: dev->capacity = 8U * 1024 * 1024;  break; // 64 Mbit (W25Q64)
        case 0x18: dev->capacity = 16U * 1024 * 1024; break; // 128 Mbit (W25Q128)
        case 0x19: dev->capacity = 32U * 1024 * 1024; break; // 256 Mbit (W25Q256)
        default:   return W25Q_ERR_ID;
    }

    dev->initialized = true;
    return W25Q_OK;
}

W25Q_Status W25Q_ReadJEDECID(W25Q_Handle *dev, uint8_t id[3])
{
    return command(dev, W25Q_CMD_JEDEC_ID, NULL, id, 3);
}

W25Q_Status W25Q_Read(W25Q_Handle *dev, uint32_t addr, uint8_t *buf, uint32_t len)
{
    if (!dev || !buf || len == 0) return W25Q_ERR_PARAM;
    if (addr + len > dev->capacity) return W25Q_ERR_PARAM;

    uint8_t hdr[4] = {
        W25Q_CMD_READ,
        (uint8_t)((addr >> 16) & 0xFF),
        (uint8_t)((addr >> 8)  & 0xFF),
        (uint8_t)(addr & 0xFF)
    };

    cs_low(dev);
    W25Q_Status st = spi_tx(dev, hdr, 4);
    if (st == W25Q_OK)
        st = spi_rx(dev, buf, (uint16_t)len);
    cs_high(dev);
    return st;
}

W25Q_Status W25Q_PageProgram(W25Q_Handle *dev, uint32_t addr,
                             const uint8_t *buf, uint16_t len)
{
    if (!dev || !buf || len == 0 || len > W25Q_PAGE_SIZE)
        return W25Q_ERR_PARAM;
    /* Нельзя пересекать границу страницы */
    if ((addr % W25Q_PAGE_SIZE) + len > W25Q_PAGE_SIZE)
        return W25Q_ERR_PARAM;

    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;

    uint8_t hdr[4] = {
        W25Q_CMD_PP,
        (uint8_t)((addr >> 16) & 0xFF),
        (uint8_t)((addr >> 8)  & 0xFF),
        (uint8_t)(addr & 0xFF)
    };

    cs_low(dev);
    st = spi_tx(dev, hdr, 4);
    if (st == W25Q_OK)
        st = spi_tx(dev, buf, len);
    cs_high(dev);

    return st;
}

W25Q_Status W25Q_Write(W25Q_Handle *dev, uint32_t addr,
                       const uint8_t *buf, uint32_t len)
{
    if (!dev || !buf || len == 0) return W25Q_ERR_PARAM;
    if (addr + len > dev->capacity) return W25Q_ERR_PARAM;

    W25Q_Status st = W25Q_OK;

    while (len > 0) {
        uint32_t page_remain = W25Q_PAGE_SIZE - (addr % W25Q_PAGE_SIZE);
        uint16_t chunk = (len < page_remain) ? (uint16_t)len : (uint16_t)page_remain;

        st = W25Q_PageProgram(dev, addr, buf, chunk);
        if (st != W25Q_OK) return st;

        st = W25Q_WaitBusy(dev, 10);
        if (st != W25Q_OK) return st;

        addr += chunk;
        buf  += chunk;
        len  -= chunk;
    }

    return W25Q_OK;
}

W25Q_Status W25Q_EraseSector(W25Q_Handle *dev, uint32_t addr)
{
    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;
    return command_addr(dev, W25Q_CMD_SE, addr);
}

W25Q_Status W25Q_EraseBlock32(W25Q_Handle *dev, uint32_t addr)
{
    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;
    return command_addr(dev, W25Q_CMD_BE32, addr);
}

W25Q_Status W25Q_EraseBlock64(W25Q_Handle *dev, uint32_t addr)
{
    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;
    return command_addr(dev, W25Q_CMD_BE64, addr);
}

W25Q_Status W25Q_EraseChip(W25Q_Handle *dev)
{
    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;
    return command(dev, W25Q_CMD_CE, NULL, NULL, 0);
}

W25Q_Status W25Q_WaitBusy(W25Q_Handle *dev, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    while (1) {
        uint8_t sr = W25Q_ReadStatusReg1(dev);
        if ((sr & 0x01) == 0) return W25Q_OK;   // BUSY = 0
        if ((HAL_GetTick() - start) >= timeout_ms)
            return W25Q_ERR_TIMEOUT;
    }
}

uint8_t W25Q_ReadStatusReg1(W25Q_Handle *dev)
{
    uint8_t sr = 0;
    command(dev, W25Q_CMD_RDSR1, NULL, &sr, 1);
    return sr;
}

W25Q_Status W25Q_WriteStatusReg1(W25Q_Handle *dev, uint8_t value)
{
    W25Q_Status st = W25Q_WriteEnable(dev);
    if (st != W25Q_OK) return st;
    return command(dev, W25Q_CMD_WRSR1, &value, NULL, 1);
}

W25Q_Status W25Q_WriteEnable(W25Q_Handle *dev)
{
    return command(dev, W25Q_CMD_WREN, NULL, NULL, 0);
}

W25Q_Status W25Q_WriteDisable(W25Q_Handle *dev)
{
    return command(dev, W25Q_CMD_WRDI, NULL, NULL, 0);
}