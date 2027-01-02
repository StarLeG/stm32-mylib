#ifndef W25Q_H
#define W25Q_H

#if defined(STM32F0xx)
#include "stm32f0xx_hal.h"
#elif defined(STM32F1xx)
#include "stm32f1xx_hal.h"
#elif defined(STM32F2xx)
#include "stm32f2xx_hal.h"
#elif defined(STM32F3xx)
#include "stm32f3xx_hal.h"
#elif defined(STM32F4xx)
#include "stm32f4xx_hal.h"
#elif defined(STM32F7xx)
#include "stm32f7xx_hal.h"
#elif defined(STM32G0xx)
#include "stm32g0xx_hal.h"
#elif defined(STM32G4xx)
#include "stm32g4xx_hal.h"
#elif defined(STM32H7xx)
#include "stm32h7xx_hal.h"
#elif defined(STM32L0xx)
#include "stm32l0xx_hal.h"
#elif defined(STM32L1xx)
#include "stm32l1xx_hal.h"
#elif defined(STM32L4xx)
#include "stm32l4xx_hal.h"
#elif defined(STM32L5xx)
#include "stm32l5xx_hal.h"
#elif defined(STM32U5xx)
#include "stm32u5xx_hal.h"
#elif defined(STM32WBxx)
#include "stm32wbxx_hal.h"
#elif defined(STM32WLxx)
#include "stm32wlxx_hal.h"
#else
#error "Unsupported STM32 family"
#endif
#include <stdint.h>
#include <stdbool.h>

/* ======================== Коды возврата ======================== */
typedef enum {
    W25Q_OK = 0,
    W25Q_ERR_SPI,
    W25Q_ERR_TIMEOUT,
    W25Q_ERR_ID,
    W25Q_ERR_PARAM
} W25Q_Status;

/* ======================== Основные команды W25Q ======================== */
#define W25Q_CMD_WREN        0x06   // Write Enable
#define W25Q_CMD_WRDI        0x04   // Write Disable
#define W25Q_CMD_RDSR1       0x05   // Read Status Register 1
#define W25Q_CMD_WRSR1       0x01   // Write Status Register 1
#define W25Q_CMD_READ        0x03   // Read Data
#define W25Q_CMD_PP          0x02   // Page Program
#define W25Q_CMD_SE          0x20   // Sector Erase (4 KB)
#define W25Q_CMD_BE32        0x52   // Block Erase (32 KB)
#define W25Q_CMD_BE64        0xD8   // Block Erase (64 KB)
#define W25Q_CMD_CE          0xC7   // Chip Erase
#define W25Q_CMD_JEDEC_ID    0x9F   // JEDEC ID

/* ======================== Размеры ======================== */
#define W25Q_PAGE_SIZE       256U
#define W25Q_SECTOR_SIZE     4096U
#define W25Q_BLOCK32_SIZE    32768U
#define W25Q_BLOCK64_SIZE    65536U

/* ======================== Дескриптор ======================== */
typedef struct {
    SPI_HandleTypeDef *hspi;      // SPI-периферия
    GPIO_TypeDef      *cs_port;   // Порт CS
    uint16_t           cs_pin;    // Пин CS
    uint32_t           capacity;  // Ёмкость в байтах (определяется по JEDEC ID)
    bool               initialized;
} W25Q_Handle;

/* ======================== API ======================== */

/**
 * @brief  Инициализация библиотеки и определение ёмкости чипа.
 * @param  dev       Указатель на дескриптор
 * @param  hspi      Указатель на SPI handle (после MX_SPIx_Init)
 * @param  cs_port   Порт Chip Select
 * @param  cs_pin    Пин Chip Select
 * @retval W25Q_OK при успехе
 */
W25Q_Status W25Q_Init(W25Q_Handle *dev,
                      SPI_HandleTypeDef *hspi,
                      GPIO_TypeDef *cs_port,
                      uint16_t cs_pin);

/**
 * @brief  Чтение JEDEC ID (3 байта).
 * @param  dev   Дескриптор
 * @param  id    Буфер для ID [0]=Manufacturer, [1]=Memory Type, [2]=Capacity
 * @retval W25Q_OK при успехе
 */
W25Q_Status W25Q_ReadJEDECID(W25Q_Handle *dev, uint8_t id[3]);

/**
 * @brief  Чтение произвольного диапазона (без ограничений по границам).
 * @param  dev     Дескриптор
 * @param  addr    Адрес начала
 * @param  buf     Буфер приёма
 * @param  len     Количество байт
 * @retval W25Q_OK при успехе
 */
W25Q_Status W25Q_Read(W25Q_Handle *dev, uint32_t addr, uint8_t *buf, uint32_t len);

/**
 * @brief  Запись произвольного диапазона.
 *         Автоматически разбивает на страницы по 256 байт.
 * @note   Перед записью область должна быть очищена (стёрта).
 * @param  dev     Дескриптор
 * @param  addr    Адрес начала
 * @param  buf     Данные
 * @param  len     Количество байт
 * @retval W25Q_OK при успехе
 */
W25Q_Status W25Q_Write(W25Q_Handle *dev, uint32_t addr, const uint8_t *buf, uint32_t len);

/**
 * @brief  Программирование одной страницы (не более 256 байт,
 *         не должен пересекать границу 256-байтной страницы).
 */
W25Q_Status W25Q_PageProgram(W25Q_Handle *dev, uint32_t addr,
                             const uint8_t *buf, uint16_t len);

/**
 * @brief  Стирание сектора 4 КБ, содержащего addr.
 */
W25Q_Status W25Q_EraseSector(W25Q_Handle *dev, uint32_t addr);

/**
 * @brief  Стирание блока 32 КБ.
 */
W25Q_Status W25Q_EraseBlock32(W25Q_Handle *dev, uint32_t addr);

/**
 * @brief  Стирание блока 64 КБ.
 */
W25Q_Status W25Q_EraseBlock64(W25Q_Handle *dev, uint32_t addr);

/**
 * @brief  Полное стирание чипа.
 */
W25Q_Status W25Q_EraseChip(W25Q_Handle *dev);

/**
 * @brief  Ожидание завершения внутренней операции (опрос BUSY).
 * @param  timeout_ms  Таймаут в миллисекундах
 * @retval W25Q_OK, если чип освободился; W25Q_ERR_TIMEOUT при превышении
 */
W25Q_Status W25Q_WaitBusy(W25Q_Handle *dev, uint32_t timeout_ms);

/**
 * @brief  Чтение статусного регистра 1.
 */
uint8_t W25Q_ReadStatusReg1(W25Q_Handle *dev);

/**
 * @brief  Установка бита защиты от записи / снятие защиты (SR1).
 */
W25Q_Status W25Q_WriteStatusReg1(W25Q_Handle *dev, uint8_t value);

/**
 * @brief  Установка/сброс Write Enable.
 */
W25Q_Status W25Q_WriteEnable(W25Q_Handle *dev);
W25Q_Status W25Q_WriteDisable(W25Q_Handle *dev);

#endif // W25Q_H