#include "esp01.h"

#include <stdio.h>
#include <string.h>

#define AT_RX_IDLE_GAP_MS 30U

static uint16_t receiveWithTimeout(UART_HandleTypeDef *huart, uint8_t *buf,
                                   uint16_t maxLen, uint32_t timeoutMs)
{
    uint32_t start = HAL_GetTick();
    uint32_t lastByte = start;
    uint16_t len = 0;

    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t byte;

        if (HAL_UART_Receive(huart, &byte, 1, 5) == HAL_OK) {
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

void espInit(Esp01 *esp, UART_HandleTypeDef *huart)
{
    esp->huart = huart;
    esp->connected = false;
}

EspStatus espSendCommand(Esp01 *esp, const char *command,
                         char *response, uint16_t responseSize,
                         uint32_t timeoutMs)
{
    char txBuf[160];
    char localResp[256];
    int txLen;
    uint16_t respLen;

    txLen = snprintf(txBuf, sizeof(txBuf), "%s\r\n", command);
    if (txLen < 0) {
        return ESP_ERROR;
    }

    HAL_UART_Transmit(esp->huart, (uint8_t *)txBuf, (uint16_t)txLen, 200);

    respLen = receiveWithTimeout(esp->huart, (uint8_t *)localResp,
                                 sizeof(localResp) - 1U, timeoutMs);
    localResp[respLen] = '\0';

    if (response != NULL && responseSize > 0U) {
        size_t copyLen = (respLen < (uint16_t)(responseSize - 1U))
                        ? respLen : (uint16_t)(responseSize - 1U);
        memcpy(response, localResp, copyLen);
        response[copyLen] = '\0';
    }

    if (strstr(localResp, "OK") != NULL || strstr(localResp, "ready") != NULL) {
        return ESP_OK;
    }
    if (strstr(localResp, "ERROR") != NULL || strstr(localResp, "FAIL") != NULL) {
        return ESP_ERROR;
    }

    return ESP_TIMEOUT;
}

EspStatus espTest(Esp01 *esp, uint32_t timeoutMs)
{
    return espSendCommand(esp, "AT", NULL, 0, timeoutMs);
}

EspStatus espReset(Esp01 *esp, uint32_t timeoutMs)
{
    esp->connected = false;
    /* AT+RST обычно отвечает "OK" сразу, а "ready" печатает чуть позже,
       уже после перезагрузки - дайте модулю 2-3 с перед следующей
       командой (см. пункт 3 в esp01.h) */
    return espSendCommand(esp, "AT+RST", NULL, 0, timeoutMs);
}

EspStatus espJoinAp(Esp01 *esp, const char *ssid, const char *password,
                    uint32_t timeoutMs)
{
    char cmd[128];
    EspStatus status;

    status = espSendCommand(esp, "AT+CWMODE=1", NULL, 0, 1000); /* режим станции */
    if (status != ESP_OK) {
        return status;
    }

    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", ssid, password);

    return espSendCommand(esp, cmd, NULL, 0, timeoutMs);
}

EspStatus espGetIp(Esp01 *esp, uint8_t ip[4], uint32_t timeoutMs)
{
    char resp[192];
    EspStatus status = espSendCommand(esp, "AT+CIFSR", resp, sizeof(resp),
                                      timeoutMs);

    if (status != ESP_OK) {
        return status;
    }

    char *p = strstr(resp, "STAIP,\"");
    if (p == NULL) {
        return ESP_ERROR;
    }
    p += strlen("STAIP,\"");

    unsigned int a, b, c, d;
    if (sscanf(p, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) {
        return ESP_ERROR;
    }

    ip[0] = (uint8_t)a;
    ip[1] = (uint8_t)b;
    ip[2] = (uint8_t)c;
    ip[3] = (uint8_t)d;

    return ESP_OK;
}

EspStatus espTcpConnect(Esp01 *esp, const char *host, uint16_t port,
                        uint32_t timeoutMs)
{
    char cmd[160];

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u", host,
            (unsigned int)port);

    EspStatus status = espSendCommand(esp, cmd, NULL, 0, timeoutMs);
    esp->connected = (status == ESP_OK);

    return status;
}

EspStatus espTcpSend(Esp01 *esp, const uint8_t *data, uint16_t len,
                    uint32_t timeoutMs)
{
    char cmd[32];
    char txBuf[40];
    char resp[16];
    char confirm[64];
    int txLen;
    uint16_t respLen;
    uint16_t confirmLen;

    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u", (unsigned int)len);
    txLen = snprintf(txBuf, sizeof(txBuf), "%s\r\n", cmd);
    HAL_UART_Transmit(esp->huart, (uint8_t *)txBuf, (uint16_t)txLen, 200);

    /* ждём приглашение ">" перед тем как слать сами данные */
    respLen = receiveWithTimeout(esp->huart, (uint8_t *)resp,
                                 sizeof(resp) - 1U, 1000U);
    resp[respLen] = '\0';
    if (strchr(resp, '>') == NULL) {
        return ESP_ERROR;
    }

    HAL_UART_Transmit(esp->huart, (uint8_t *)data, len, timeoutMs);

    confirmLen = receiveWithTimeout(esp->huart, (uint8_t *)confirm,
                                    sizeof(confirm) - 1U, timeoutMs);
    confirm[confirmLen] = '\0';

    return (strstr(confirm, "SEND OK") != NULL) ? ESP_OK : ESP_ERROR;
}

uint16_t espTcpReceive(Esp01 *esp, uint8_t *buf, uint16_t maxLen,
                       uint32_t timeoutMs)
{
    static const char target[] = "+IPD,";
    uint32_t start = HAL_GetTick();
    uint8_t markerLen = 0;

    /* 1. ищем начало кадра "+IPD," в потоке, побайтово */
    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t byte;

        if (HAL_UART_Receive(esp->huart, &byte, 1, 5) != HAL_OK) {
            continue;
        }

        if (byte == (uint8_t)target[markerLen]) {
            markerLen++;
            if (markerLen == (sizeof(target) - 1U)) {
                break; /* нашли "+IPD," целиком */
            }
        } else {
            markerLen = (byte == (uint8_t)target[0]) ? 1U : 0U;
        }
    }

    if (markerLen != (sizeof(target) - 1U)) {
        return 0; /* за отведённое время данных не пришло */
    }

    /* 2. читаем десятичную длину данных до символа ':' */
    uint16_t dataLen = 0;
    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        uint8_t byte;

        if (HAL_UART_Receive(esp->huart, &byte, 1, 5) != HAL_OK) {
            continue;
        }
        if (byte == (uint8_t)':') {
            break;
        }
        if (byte >= (uint8_t)'0' && byte <= (uint8_t)'9') {
            dataLen = (uint16_t)(dataLen * 10U + (uint16_t)(byte - (uint8_t)'0'));
        }
    }

    /* 3. читаем сами данные (если пришло больше, чем влезает в buf,
       остаток будет потерян - увеличьте maxLen) */
    uint16_t toRead = (dataLen < maxLen) ? dataLen : maxLen;
    uint16_t got = 0;

    while (got < toRead && (uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        if (HAL_UART_Receive(esp->huart, &buf[got], 1, 5) == HAL_OK) {
            got++;
        }
    }

    return got;
}

void espTcpClose(Esp01 *esp)
{
    espSendCommand(esp, "AT+CIPCLOSE", NULL, 0, 1000);
    esp->connected = false;
}

bool espTcpIsConnected(Esp01 *esp)
{
    return esp->connected;
}
