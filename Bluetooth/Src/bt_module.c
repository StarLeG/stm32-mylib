#include "bt_module.h"

#include <stdio.h>
#include <string.h>

#define AT_RX_IDLE_GAP_MS 20U /* пауза после последнего байта - ответ закончился */

static uint16_t receiveWithTimeout(UART_HandleTypeDef *huart, uint8_t *buf,
                                   uint16_t maxLen, uint32_t timeoutMs)
{
    uint32_t start = HAL_GetTick();
    uint32_t lastByte = start;
    uint16_t len = 0;

    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t byte;

        if (HAL_UART_Receive(huart, &byte, 1, 2) == HAL_OK) {
            if (len < maxLen) {
                buf[len++] = byte;
            }
            lastByte = HAL_GetTick();
        } else if (len > 0U
                   && (uint32_t)(HAL_GetTick() - lastByte) >= AT_RX_IDLE_GAP_MS) {
            break; /* пауза после последнего байта - ответ закончился */
        }
    }

    return len;
}

void btInit(BtModule *bt, UART_HandleTypeDef *huart, BtModuleType type,
           GPIO_TypeDef *keyPort, uint16_t keyPin,
           GPIO_TypeDef *statePort, uint16_t statePin)
{
    bt->huart = huart;
    bt->type = type;
    bt->keyPort = keyPort;
    bt->keyPin = keyPin;
    bt->statePort = statePort;
    bt->statePin = statePin;
}

void btEnterAtMode(BtModule *bt)
{
    if (bt->keyPort != NULL) {
        HAL_GPIO_WritePin(bt->keyPort, bt->keyPin, GPIO_PIN_SET);
    }
    /* для классического AT-режима HC-05 модуль нужно перезагрузить
       (питанием или кнопкой RESET) уже с поднятым KEY/EN - программно
       это сделать нельзя, см. пункт 2 в bt_module.h */
}

void btExitAtMode(BtModule *bt)
{
    if (bt->keyPort != NULL) {
        HAL_GPIO_WritePin(bt->keyPort, bt->keyPin, GPIO_PIN_RESET);
    }
}

void btSetUartBaud(BtModule *bt, uint32_t baud)
{
    HAL_UART_DeInit(bt->huart);
    bt->huart->Init.BaudRate = baud;
    HAL_UART_Init(bt->huart);
}

BtStatus btSendCommand(BtModule *bt, const char *command,
                       char *response, uint16_t responseSize,
                       uint32_t timeoutMs)
{
    char txBuf[80];
    int txLen;

    /* HC-05 обязательно требует завершающие \r\n; большинство клонов
       HC-06 тоже их принимают, хотя не требуют - добавляем всегда,
       чтобы не зависеть от конкретной прошивки */
    txLen = snprintf(txBuf, sizeof(txBuf), "%s\r\n", command);
    if (txLen < 0) {
        return BT_INVALID_PARAM;
    }

    HAL_UART_Transmit(bt->huart, (uint8_t *)txBuf, (uint16_t)txLen, 100);

    uint16_t respLen;
    if (response != NULL && responseSize > 0U) {
        respLen = receiveWithTimeout(bt->huart, (uint8_t *)response,
                                     (uint16_t)(responseSize - 1U), timeoutMs);
        response[respLen] = '\0';
    } else {
        uint8_t dummy[64];
        respLen = receiveWithTimeout(bt->huart, dummy, sizeof(dummy), timeoutMs);
    }

    return (respLen > 0U) ? BT_OK : BT_TIMEOUT;
}

BtStatus btSetName(BtModule *bt, const char *name, uint32_t timeoutMs)
{
    char cmd[48];
    char resp[32];

    if (bt->type == BT_HC05) {
        snprintf(cmd, sizeof(cmd), "AT+NAME=%s", name);
    } else {
        snprintf(cmd, sizeof(cmd), "AT+NAME%s", name); /* у части клонов HC-06 без "=" */
    }

    return btSendCommand(bt, cmd, resp, sizeof(resp), timeoutMs);
}

BtStatus btSetPin(BtModule *bt, const char *pinCode, uint32_t timeoutMs)
{
    char cmd[32];
    char resp[32];

    if (bt->type == BT_HC05) {
        snprintf(cmd, sizeof(cmd), "AT+PSWD=%s", pinCode);
    } else {
        snprintf(cmd, sizeof(cmd), "AT+PIN%s", pinCode); /* см. пункт 3 в bt_module.h */
    }

    return btSendCommand(bt, cmd, resp, sizeof(resp), timeoutMs);
}

BtStatus btSetBaudRate(BtModule *bt, uint32_t baud, uint32_t timeoutMs)
{
    char cmd[32];
    char resp[32];

    if (bt->type == BT_HC05) {
        snprintf(cmd, sizeof(cmd), "AT+UART=%lu,0,0", (unsigned long)baud);
    } else {
        /* у HC-06 команда принимает не саму скорость, а её номер в
           таблице - частая путаница у новичков */
        uint8_t code;

        switch (baud) {
        case 1200:   code = 1U; break;
        case 2400:   code = 2U; break;
        case 4800:   code = 3U; break;
        case 9600:   code = 4U; break;
        case 19200:  code = 5U; break;
        case 38400:  code = 6U; break;
        case 57600:  code = 7U; break;
        case 115200: code = 8U; break;
        default:     return BT_INVALID_PARAM;
        }

        snprintf(cmd, sizeof(cmd), "AT+BAUD%u", code);
    }

    return btSendCommand(bt, cmd, resp, sizeof(resp), timeoutMs);
}

BtStatus btSetRole(BtModule *bt, bool master, uint32_t timeoutMs)
{
    char cmd[16];
    char resp[32];

    if (bt->type != BT_HC05) {
        return BT_NOT_SUPPORTED; /* HC-06 - только ведомый, роль не меняется */
    }

    snprintf(cmd, sizeof(cmd), "AT+ROLE=%u", master ? 1U : 0U);

    return btSendCommand(bt, cmd, resp, sizeof(resp), timeoutMs);
}

void btSend(BtModule *bt, const uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(bt->huart, (uint8_t *)data, len, 1000);
}

uint16_t btReceive(BtModule *bt, uint8_t *buf, uint16_t maxLen, uint32_t timeoutMs)
{
    return receiveWithTimeout(bt->huart, buf, maxLen, timeoutMs);
}

bool btIsConnected(BtModule *bt)
{
    if (bt->statePort == NULL) {
        return false; /* вывод STATE не подключен - статус недоступен */
    }

    return HAL_GPIO_ReadPin(bt->statePort, bt->statePin) == GPIO_PIN_SET;
}
