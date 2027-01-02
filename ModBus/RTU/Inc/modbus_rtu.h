#ifndef MODBUS_RTU_H
#define MODBUS_RTU_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Modbus RTU (двоичный режим) поверх USART + переходник TTL-RS485 (MAX485).
    Поддержаны функции 0x03 (чтение Holding), 0x04 (чтение Input),
    0x06 (запись одного регистра), 0x10 (запись нескольких регистров).
    Режим Modbus ASCII не реализован - на практике почти не встречается.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение MAX485
       RO -> RX выбранного USART        DI -> TX выбранного USART
       DE и RE соединить вместе и подключить к одному GPIO (ниже - DE_Pin).
       A/B -> линия RS485, подтяжки 120 Ом на концах линии при необходимости.

    2. CubeMX
       USARTx: Asynchronous, скорость и четность - как в вашей сети Modbus
               (нужно одинаково на всех устройствах, обычно 9600 8E1 или 8N1).
       DE_Pin: GPIO_Output, начальный уровень Low (приём по умолчанию).
       Для слейва нужно разрешить прерывание USARTx в NVIC (Interrupt Enable).
       Для мастера прерывание не обязательно.

    3. Файлы
       modbus_rtu.h в Core/Inc, modbus_rtu.c в Core/Src.
       Для CMake добавить Core/Src/modbus_rtu.c в target_sources().

    4. Мастер (опрос чужих устройств)
       ModbusBus bus;
       modbusBusInit(&bus, &huart2, DE_GPIO_Port, DE_Pin);

       uint16_t values[4];
       uint8_t exCode = 0;
       ModbusStatus st = modbusMasterReadHolding(&bus, 1, 0, 4, values,
                                                 200, &exCode);
       if (st == MODBUS_OK) {
           ... values[0..3] ...
       }

       Функции блокирующие (ждут ответ до timeoutMs), из прерываний
       не вызывать. Для опроса нескольких приборов подряд выдерживайте
       паузу хотя бы 10 мс между запросами.

    5. Слейв (отвечать на запросы мастера)
       uint16_t holding[10]; -- ваши регистры, адреса 0..9

       ModbusSlave slave;
       modbusSlaveInit(&slave, &huart2, DE_GPIO_Port, DE_Pin,
                       1, holding, 10);     1 - адрес слейва в сети

       В main.c, в цикле while (1):
           modbusSlavePoll(&slave);

       Раз в 1 мс, из SysTick_Handler:
           modbusSlaveTick(&slave);

       В stm32f4xx_it.c (или где описан обработчик USARTx):
           void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
           {
               if (huart->Instance == USART2) {
                   modbusSlaveOnRxByte(&slave);
               }
           }

       Регистры holding[] можно менять из своего кода в любой момент -
       слейв всегда отдаёт мастеру их текущее значение.

    6. Несколько шин
       Для второй линии RS485 заведите свою пару ModbusBus/ModbusSlave
       со своим huart и своим DE_Pin, вызовы Tick/Poll дублируются для неё.

    7. Если не работает
       MODBUS_TIMEOUT: нет ответа. Проверить адрес устройства, скорость,
       чётность, целостность линии A/B, не перепутаны ли RO/DI на MAX485.
       MODBUS_CRC_ERROR: ответ пришёл, но повреждён (шумы, обрыв,
       неверная скорость обмена).
       MODBUS_EXCEPTION: устройство ответило кодом ошибки (exCode):
           1 - неизвестная функция, 2 - неверный адрес регистра,
           3 - неверное значение, 4 - ошибка на самом устройстве.
*/

#include <stdbool.h>
#include <stdint.h>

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

#ifdef __cplusplus
extern "C" {
#endif

/* Пауза между байтами, после которой кадр считается завершённым.
   4 мс с запасом годится для скоростей от 1200 до 115200 бод. */
#ifndef MODBUS_FRAME_GAP_MS
#define MODBUS_FRAME_GAP_MS 4U
#endif

#define MODBUS_RTU_MAX_FRAME 256U

/* Результат операции */
typedef enum {
    MODBUS_OK = 0,
    MODBUS_TIMEOUT,          /* устройство не ответило */
    MODBUS_CRC_ERROR,        /* ответ поврежден */
    MODBUS_INVALID_RESPONSE, /* ответ не по протоколу или не по запросу */
    MODBUS_EXCEPTION         /* устройство вернуло код ошибки, см. exceptionCode */
} ModbusStatus;

/* Канал RS485: USART + вывод DE/RE */
typedef struct {
    UART_HandleTypeDef *huart;
    GPIO_TypeDef *dePort;
    uint16_t dePin;
} ModbusBus;

/* Слейв: канал + адрес + таблица регистров Holding */
typedef struct {
    ModbusBus bus;
    uint8_t address;
    uint16_t *holdingRegs;
    uint16_t holdingCount;

    uint8_t rxBuf[MODBUS_RTU_MAX_FRAME];
    volatile uint16_t rxLen;
    volatile uint32_t lastByteTick;
    volatile bool frameReady;
    uint8_t rxByte; /* буфер приёма одного байта для HAL_UART_Receive_IT */
} ModbusSlave;

/* ---------- Общее ---------- */

/* Настройка канала (нужна и мастеру, и как часть ModbusSlave) */
void modbusBusInit(ModbusBus *bus, UART_HandleTypeDef *huart,
                   GPIO_TypeDef *dePort, uint16_t dePin);

/* ---------- Мастер ---------- */

/* Чтение Holding-регистров (функция 0x03), не более 125 за раз */
ModbusStatus modbusMasterReadHolding(ModbusBus *bus, uint8_t slaveAddr,
                                     uint16_t startReg, uint16_t count,
                                     uint16_t *values, uint32_t timeoutMs,
                                     uint8_t *exceptionCode);

/* Чтение Input-регистров (функция 0x04), не более 125 за раз */
ModbusStatus modbusMasterReadInput(ModbusBus *bus, uint8_t slaveAddr,
                                   uint16_t startReg, uint16_t count,
                                   uint16_t *values, uint32_t timeoutMs,
                                   uint8_t *exceptionCode);

/* Запись одного регистра (функция 0x06) */
ModbusStatus modbusMasterWriteSingle(ModbusBus *bus, uint8_t slaveAddr,
                                     uint16_t reg, uint16_t value,
                                     uint32_t timeoutMs, uint8_t *exceptionCode);

/* Запись нескольких регистров (функция 0x10), не более 123 за раз */
ModbusStatus modbusMasterWriteMultiple(ModbusBus *bus, uint8_t slaveAddr,
                                       uint16_t startReg,
                                       const uint16_t *values, uint16_t count,
                                       uint32_t timeoutMs,
                                       uint8_t *exceptionCode);

/* ---------- Слейв ---------- */

/* Инициализация и запуск приёма. holdingRegs - ваш массив, им владеете вы. */
void modbusSlaveInit(ModbusSlave *slave, UART_HandleTypeDef *huart,
                     GPIO_TypeDef *dePort, uint16_t dePin, uint8_t address,
                     uint16_t *holdingRegs, uint16_t holdingCount);

/* Вызывать из HAL_UART_RxCpltCallback для нужного huart */
void modbusSlaveOnRxByte(ModbusSlave *slave);

/* Вызывать раз в 1 мс из SysTick_Handler. Лёгкая, долгой работы не делает. */
void modbusSlaveTick(ModbusSlave *slave);

/* Вызывать в цикле while(1). Разбирает готовый кадр и отправляет ответ.
   true, если запрос был обработан (в т.ч. если он не для этого адреса). */
bool modbusSlavePoll(ModbusSlave *slave);

#ifdef __cplusplus
}
#endif

#endif /* MODBUS_RTU_H */
