#ifndef MODBUS_TCP_H
#define MODBUS_TCP_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Modbus TCP поверх модуля W5500 (см. w5500.h - это транспорт, подключите
    его первым). Поддержаны функции 0x03 (чтение Holding), 0x04 (чтение
    Input), 0x06 (запись одного регистра), 0x10 (запись нескольких
    регистров). Функции с катушками (coils, 0x01/0x02/0x05) не реализованы.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Сначала настройте транспорт (см. w5500.h):
       W5500 eth;
       w5500Init(&eth, &hspi2, CS_GPIO_Port, CS_Pin, RST_GPIO_Port, RST_Pin);
       w5500ConfigNetwork(&eth, mac, ip, mask, gateway);

    2. Мастер (сами подключаемся к чужому серверу, например к
       https://modbus-sendbox.electroman.by/ - её адрес: порт 5020,
       Unit ID 1 - обычный uint16)

       ModbusTcpMaster modbus;
       modbusTcpMasterInit(&modbus, &eth, 0);      0 - номер сокета W5500

       uint8_t serverIp[4] = { ... };   IP сервера (DNS не поддержан,
                                        узнать адрес заранее, см. w5500.h)
       modbusTcpConnect(&modbus, serverIp, 5020, 10000, 2000);
                                  порт сервера, свой порт, таймаут 2000 мс

       uint16_t values[4];
       uint8_t exCode = 0;
       if (modbusTcpIsConnected(&modbus)) {
           ModbusTcpStatus st = modbusTcpReadHolding(&modbus, 1, 0, 4,
                                                     values, 500, &exCode);
           if (st == MODBUS_TCP_OK) { ... values[0..3] ... }
       }

       Если соединение разорвано (modbusTcpIsConnected() вернула false),
       вызовите modbusTcpConnect() заново.

    3. Слейв (становимся TCP-сервером, нас опрашивает внешний мастер/SCADA)

       uint16_t holding[10];  ваши регистры, адреса 0..9

       ModbusTcpSlave slave;
       modbusTcpSlaveInit(&slave, &eth, 0, 502, 1, holding, 10);
                                 сокет 0, порт 502, Unit ID 1

       В цикле while (1):
           modbusTcpSlavePoll(&slave);

       Поддержаны те же функции, что и у слейва modbus_rtu (0x03/0x06/0x10).
       Если нужно отдавать те же данные ещё и на 0x04 (Input), добавьте
       обработку этой функции в modbusTcpSlavePoll() рядом с 0x03.

    4. Несколько соединений
       W5500 даёт 8 независимых сокетов. Для другого сервера или другого
       входящего клиента заведите свой ModbusTcpMaster/ModbusTcpSlave
       с другим номером сокета у того же W5500.

    5. Если не работает
       MODBUS_TCP_NOT_CONNECTED: соединение не установлено или разорвано -
       проверить modbusTcpConnect()/состояние сокета.
       MODBUS_TCP_TIMEOUT: сервер не ответил за отведённое время.
       MODBUS_TCP_EXCEPTION: сервер ответил кодом ошибки (exceptionCode),
       коды те же, что в Modbus RTU.
*/

#include <stdbool.h>
#include <stdint.h>

#include "w5500.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MODBUS_TCP_OK = 0,
    MODBUS_TCP_TIMEOUT,
    MODBUS_TCP_NOT_CONNECTED,
    MODBUS_TCP_INVALID_RESPONSE,
    MODBUS_TCP_EXCEPTION
} ModbusTcpStatus;

/* ---------- Мастер ---------- */

typedef struct {
    W5500 *eth;
    uint8_t socket;
    uint16_t transactionId;
} ModbusTcpMaster;

void modbusTcpMasterInit(ModbusTcpMaster *master, W5500 *eth, uint8_t socket);

/* Подключиться к серверу. srcPort - свой исходящий порт (любой свободный). */
ModbusTcpStatus modbusTcpConnect(ModbusTcpMaster *master,
                                 const uint8_t serverIp[4],
                                 uint16_t serverPort, uint16_t srcPort,
                                 uint32_t timeoutMs);

bool modbusTcpIsConnected(ModbusTcpMaster *master);
void modbusTcpDisconnect(ModbusTcpMaster *master);

ModbusTcpStatus modbusTcpReadHolding(ModbusTcpMaster *master, uint8_t unitId,
                                     uint16_t startReg, uint16_t count,
                                     uint16_t *values, uint32_t timeoutMs,
                                     uint8_t *exceptionCode);
ModbusTcpStatus modbusTcpReadInput(ModbusTcpMaster *master, uint8_t unitId,
                                   uint16_t startReg, uint16_t count,
                                   uint16_t *values, uint32_t timeoutMs,
                                   uint8_t *exceptionCode);
ModbusTcpStatus modbusTcpWriteSingle(ModbusTcpMaster *master, uint8_t unitId,
                                     uint16_t reg, uint16_t value,
                                     uint32_t timeoutMs,
                                     uint8_t *exceptionCode);
ModbusTcpStatus modbusTcpWriteMultiple(ModbusTcpMaster *master, uint8_t unitId,
                                       uint16_t startReg,
                                       const uint16_t *values, uint16_t count,
                                       uint32_t timeoutMs,
                                       uint8_t *exceptionCode);

/* ---------- Слейв ---------- */

typedef struct {
    W5500 *eth;
    uint8_t socket;
    uint16_t port;
    uint8_t unitId;
    uint16_t *holdingRegs;
    uint16_t holdingCount;
} ModbusTcpSlave;

void modbusTcpSlaveInit(ModbusTcpSlave *slave, W5500 *eth, uint8_t socket,
                        uint16_t port, uint8_t unitId,
                        uint16_t *holdingRegs, uint16_t holdingCount);

/* Вызывать в цикле while(1). true, если запрос был обработан. */
bool modbusTcpSlavePoll(ModbusTcpSlave *slave);

#ifdef __cplusplus
}
#endif

#endif /* MODBUS_TCP_H */
