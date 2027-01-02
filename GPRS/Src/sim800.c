#include "sim800.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AT_RX_IDLE_GAP_MS 50U /* у SIM800L паузы в ответах чуть больше, чем у Wi-Fi/BT-модулей */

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
            break;
        }
    }

    return len;
}

/* Извлечь N-ю строку в кавычках ("occurrence"-ю по счёту, с 1) из текста */
static bool extractQuoted(const char *str, int occurrence, char *out,
                          uint16_t outSize)
{
    int count = 0;
    const char *p = str;

    while ((p = strchr(p, '"')) != NULL) {
        const char *start = p + 1;
        const char *end = strchr(start, '"');

        if (end == NULL) {
            return false;
        }

        count++;
        if (count == occurrence) {
            size_t len = (size_t)(end - start);

            if (len >= outSize) {
                len = (size_t)(outSize - 1U);
            }
            memcpy(out, start, len);
            out[len] = '\0';
            return true;
        }

        p = end + 1;
    }

    return false;
}

void sim800Init(Sim800 *sim, UART_HandleTypeDef *huart)
{
    sim->huart = huart;
}

Sim800Status sim800SendCommand(Sim800 *sim, const char *command,
                               char *response, uint16_t responseSize,
                               uint32_t timeoutMs)
{
    char txBuf[192];
    char localResp[320];
    int txLen;
    uint16_t respLen;

    txLen = snprintf(txBuf, sizeof(txBuf), "%s\r\n", command);
    if (txLen < 0) {
        return SIM800_ERROR;
    }

    HAL_UART_Transmit(sim->huart, (uint8_t *)txBuf, (uint16_t)txLen, 200);

    respLen = receiveWithTimeout(sim->huart, (uint8_t *)localResp,
                                 sizeof(localResp) - 1U, timeoutMs);
    localResp[respLen] = '\0';

    if (response != NULL && responseSize > 0U) {
        size_t copyLen = (respLen < (uint16_t)(responseSize - 1U))
                        ? respLen : (uint16_t)(responseSize - 1U);
        memcpy(response, localResp, copyLen);
        response[copyLen] = '\0';
    }

    if (strstr(localResp, "OK") != NULL) {
        return SIM800_OK;
    }
    if (strstr(localResp, "ERROR") != NULL) {
        return SIM800_ERROR;
    }

    return SIM800_TIMEOUT;
}

Sim800Status sim800Test(Sim800 *sim, uint32_t timeoutMs)
{
    return sim800SendCommand(sim, "AT", NULL, 0, timeoutMs);
}

Sim800Status sim800WaitForNetwork(Sim800 *sim, uint32_t timeoutMs)
{
    uint32_t start = HAL_GetTick();

    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs) {
        char resp[64];
        Sim800Status status = sim800SendCommand(sim, "AT+CREG?", resp,
                                                sizeof(resp), 1000);

        /* ",1" - зарегистрирован дома, ",5" - в роуминге */
        if (status == SIM800_OK
            && (strstr(resp, ",1") != NULL || strstr(resp, ",5") != NULL)) {
            return SIM800_OK;
        }

        HAL_Delay(1000);
    }

    return SIM800_TIMEOUT;
}

Sim800Status sim800GetSignalQuality(Sim800 *sim, uint8_t *rssi,
                                    uint32_t timeoutMs)
{
    char resp[64];
    Sim800Status status = sim800SendCommand(sim, "AT+CSQ", resp, sizeof(resp),
                                            timeoutMs);

    if (status != SIM800_OK) {
        return status;
    }

    char *p = strstr(resp, "+CSQ:");
    if (p == NULL) {
        return SIM800_ERROR;
    }
    p += strlen("+CSQ:");

    unsigned int value;
    if (sscanf(p, "%u", &value) != 1) {
        return SIM800_ERROR;
    }

    *rssi = (uint8_t)value;
    return SIM800_OK;
}

Sim800Status sim800SendSms(Sim800 *sim, const char *phoneNumber,
                           const char *text, uint32_t timeoutMs)
{
    char cmd[48];
    char txBuf[48];
    char resp[16];
    char confirm[96];
    int txLen;
    uint16_t respLen;
    uint16_t confirmLen;
    uint8_t ctrlZ = 0x1AU;

    Sim800Status status = sim800SendCommand(sim, "AT+CMGF=1", NULL, 0, 1000);
    if (status != SIM800_OK) {
        return status; /* текстовый режим SMS */
    }

    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"", phoneNumber);
    txLen = snprintf(txBuf, sizeof(txBuf), "%s\r", cmd); /* здесь нужен \r, не \r\n */
    HAL_UART_Transmit(sim->huart, (uint8_t *)txBuf, (uint16_t)txLen, 200);

    /* ждём приглашение ">" перед текстом сообщения */
    respLen = receiveWithTimeout(sim->huart, (uint8_t *)resp, sizeof(resp) - 1U,
                                3000U);
    resp[respLen] = '\0';
    if (strchr(resp, '>') == NULL) {
        return SIM800_ERROR;
    }

    HAL_UART_Transmit(sim->huart, (uint8_t *)text, (uint16_t)strlen(text),
                      timeoutMs);
    HAL_UART_Transmit(sim->huart, &ctrlZ, 1, 200); /* Ctrl+Z завершает ввод */

    confirmLen = receiveWithTimeout(sim->huart, (uint8_t *)confirm,
                                    sizeof(confirm) - 1U, timeoutMs);
    confirm[confirmLen] = '\0';

    return (strstr(confirm, "+CMGS") != NULL || strstr(confirm, "OK") != NULL)
         ? SIM800_OK : SIM800_ERROR;
}

Sim800Status sim800EnableSmsNotify(Sim800 *sim, uint32_t timeoutMs)
{
    Sim800Status status = sim800SendCommand(sim, "AT+CMGF=1", NULL, 0, 1000);

    if (status != SIM800_OK) {
        return status;
    }

    /* при новом SMS модуль сам пришлёт строку "+CMTI: "SM",<индекс>" */
    return sim800SendCommand(sim, "AT+CNMI=1,1,0,0,0", NULL, 0, timeoutMs);
}

bool sim800CheckIncomingSms(Sim800 *sim, char *sender, uint16_t senderSize,
                            char *text, uint16_t textSize, uint32_t timeoutMs)
{
    char line[64];
    uint16_t lineLen = receiveWithTimeout(sim->huart, (uint8_t *)line,
                                         sizeof(line) - 1U, timeoutMs);
    line[lineLen] = '\0';

    char *p = strstr(line, "+CMTI:");
    if (p == NULL) {
        return false; /* новых сообщений не было */
    }

    char *comma = strchr(p, ',');
    if (comma == NULL) {
        return false;
    }
    int index = atoi(comma + 1);

    char cmd[24];
    char resp[320];
    snprintf(cmd, sizeof(cmd), "AT+CMGR=%d", index);

    if (sim800SendCommand(sim, cmd, resp, sizeof(resp), 2000) != SIM800_OK) {
        return false;
    }

    /* типичный ответ:
       +CMGR: "REC UNREAD","+79991234567",,"24/01/01,12:00:00+12"
       текст сообщения
       OK                                                           */
    if (!extractQuoted(resp, 2, sender, senderSize)) { /* 2-е поле - номер */
        return false;
    }

    char *headerEnd = strstr(resp, "\r\n");
    if (headerEnd == NULL) {
        return false;
    }
    headerEnd += 2;

    char *okPos = strstr(headerEnd, "\r\nOK");
    size_t bodyLen = (okPos != NULL) ? (size_t)(okPos - headerEnd)
                                     : strlen(headerEnd);

    while (bodyLen > 0U
           && (headerEnd[bodyLen - 1U] == '\r' || headerEnd[bodyLen - 1U] == '\n')) {
        bodyLen--;
    }
    if (bodyLen >= textSize) {
        bodyLen = (size_t)(textSize - 1U);
    }
    memcpy(text, headerEnd, bodyLen);
    text[bodyLen] = '\0';

    /* освобождаем память SIM-карты от прочитанного сообщения */
    char delCmd[24];
    snprintf(delCmd, sizeof(delCmd), "AT+CMGD=%d", index);
    sim800SendCommand(sim, delCmd, NULL, 0, 1000);

    return true;
}

Sim800Status sim800Dial(Sim800 *sim, const char *phoneNumber, uint32_t timeoutMs)
{
    char cmd[32];

    snprintf(cmd, sizeof(cmd), "ATD%s;", phoneNumber);

    return sim800SendCommand(sim, cmd, NULL, 0, timeoutMs);
}

Sim800Status sim800HangUp(Sim800 *sim, uint32_t timeoutMs)
{
    return sim800SendCommand(sim, "ATH", NULL, 0, timeoutMs);
}

Sim800Status sim800AnswerCall(Sim800 *sim, uint32_t timeoutMs)
{
    return sim800SendCommand(sim, "ATA", NULL, 0, timeoutMs);
}

bool sim800CheckIncomingCall(Sim800 *sim, uint32_t timeoutMs)
{
    char line[32];
    uint16_t len = receiveWithTimeout(sim->huart, (uint8_t *)line,
                                     sizeof(line) - 1U, timeoutMs);
    line[len] = '\0';

    return strstr(line, "RING") != NULL;
}
