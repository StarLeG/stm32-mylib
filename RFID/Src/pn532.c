#include "pn532.h"

#include <stdbool.h>
#include <string.h>

/* Адрес модуля на шине I2C, 7-битный. Задаётся аппаратно и не меняется. */
#define PN532_ADDRESS 0x24U

#define I2C_TIMEOUT_MS  100U
#define READY_WAIT_MS   200U

/* Команды модуля */
#define CMD_GET_FIRMWARE    0x02U
#define CMD_SAM             0x14U
#define CMD_IN_LIST_PASSIVE 0x4AU
#define CMD_IN_DATA_EXCHANGE 0x40U

/* Команды карты MIFARE Classic, идут внутри InDataExchange */
#define MF_AUTH_KEY_A  0x60U
#define MF_READ        0x30U
#define MF_WRITE       0xA0U

/* Кадр: 00 00 FF | LEN | LCS | TFI | ... | DCS | 00 */
#define FRAME_OVERHEAD 8U

/* Готовность модуля: младший бит статусного байта поднят */
#define STATUS_READY 0x01U

static HAL_StatusTypeDef writeFrame(Pn532 *self, const uint8_t *data, uint8_t len)
{
    uint8_t frame[64];
    uint8_t sum = 0;
    uint8_t i;

    if (len + FRAME_OVERHEAD > sizeof(frame)) {
        return HAL_ERROR;
    }

    frame[0] = 0x00;
    frame[1] = 0x00;
    frame[2] = 0xFF;
    frame[3] = (uint8_t)(len + 1U);             /* длина вместе с TFI */
    frame[4] = (uint8_t)(~frame[3] + 1U);       /* контрольная сумма длины */
    frame[5] = 0xD4;                            /* направление: хост -> модуль */

    for (i = 0; i < len; i++) {
        frame[6U + i] = data[i];
        sum = (uint8_t)(sum + data[i]);
    }
    sum = (uint8_t)(sum + 0xD4);
    frame[6U + len] = (uint8_t)(~sum + 1U);     /* контрольная сумма данных */
    frame[7U + len] = 0x00;

    return HAL_I2C_Master_Transmit(self->i2c, (uint16_t)(self->address << 1),
                                   frame, (uint16_t)(len + FRAME_OVERHEAD),
                                   I2C_TIMEOUT_MS);
}

/* Модуль поднимает младший бит статусного байта, когда ответ готов */
static bool waitReady(Pn532 *self)
{
    uint32_t start = HAL_GetTick();

    while ((uint32_t)(HAL_GetTick() - start) < READY_WAIT_MS) {
        uint8_t status = 0;

        if (HAL_I2C_Master_Receive(self->i2c, (uint16_t)(self->address << 1),
                                   &status, 1, I2C_TIMEOUT_MS) == HAL_OK
            && (status & STATUS_READY) != 0U) {
            return true;
        }
        HAL_Delay(2);
    }

    return false;
}

static Pn532Status readFrame(Pn532 *self, uint8_t *data, uint8_t *len)
{
    uint8_t raw[64];
    uint8_t payloadLen;
    uint8_t sum = 0;
    uint8_t i;

    if (HAL_I2C_Master_Receive(self->i2c, (uint16_t)(self->address << 1),
                               raw, sizeof(raw), I2C_TIMEOUT_MS) != HAL_OK) {
        return PN532_ERROR;
    }

    /* первый байт - статус готовности, кадр начинается следом */
    if (raw[1] != 0x00 || raw[2] != 0x00 || raw[3] != 0xFF) {
        return PN532_ERROR;
    }

    payloadLen = raw[4];
    if ((uint8_t)(payloadLen + raw[5]) != 0U || payloadLen < 2U) {
        return PN532_ERROR; /* контрольная сумма длины не сошлась */
    }

    /* TFI ответа должен быть 0xD5, дальше идут данные */
    if (raw[6] != 0xD5) {
        return PN532_ERROR;
    }

    for (i = 0; i < payloadLen; i++) {
        sum = (uint8_t)(sum + raw[6U + i]);
    }
    if ((uint8_t)(sum + raw[6U + payloadLen]) != 0U) {
        return PN532_ERROR; /* контрольная сумма данных не сошлась */
    }

    if (payloadLen - 2U > *len) {
        return PN532_ERROR;
    }
    *len = (uint8_t)(payloadLen - 2U);
    memcpy(data, &raw[7], *len);

    return PN532_OK;
}

/* Отправить команду и дождаться ответа. answer[0] - код команды плюс один. */
static Pn532Status command(Pn532 *self, const uint8_t *cmd, uint8_t cmdLen,
                           uint8_t *answer, uint8_t *answerLen)
{
    if (writeFrame(self, cmd, cmdLen) != HAL_OK) {
        return PN532_ERROR;
    }
    if (!waitReady(self)) {
        return PN532_ERROR;
    }

    return readFrame(self, answer, answerLen);
}

Pn532Status pn532Init(Pn532 *self, I2C_HandleTypeDef *i2c)
{
    /* SAMConfiguration: обычный режим, таймаут 0x01, без прерывания */
    const uint8_t sam[4] = { CMD_SAM, 0x01, 0x01, 0x00 };
    uint8_t answer[8];
    uint8_t len = sizeof(answer);
    uint8_t version[4];

    self->i2c = i2c;
    self->address = PN532_ADDRESS;

    HAL_Delay(10); /* модуль поднимается после питания не сразу */

    if (pn532GetFirmware(self, version) != PN532_OK) {
        return PN532_ERROR;
    }

    if (command(self, sam, sizeof(sam), answer, &len) != PN532_OK
        || len < 1U || answer[0] != (uint8_t)(CMD_SAM + 1U)) {
        return PN532_ERROR;
    }

    return PN532_OK;
}

Pn532Status pn532GetFirmware(Pn532 *self, uint8_t version[4])
{
    const uint8_t cmd = CMD_GET_FIRMWARE;
    uint8_t answer[8];
    uint8_t len = sizeof(answer);

    if (command(self, &cmd, 1, answer, &len) != PN532_OK
        || len < 5U || answer[0] != (uint8_t)(CMD_GET_FIRMWARE + 1U)) {
        return PN532_ERROR;
    }

    memcpy(version, &answer[1], 4);

    return PN532_OK;
}

Pn532Status pn532ReadCard(Pn532 *self, Pn532Uid *uid)
{
    /* InListPassive target: одна карта, 106 кбит/с (ISO 14443A) */
    const uint8_t cmd[3] = { CMD_IN_LIST_PASSIVE, 0x01, 0x00 };
    uint8_t answer[32];
    uint8_t len = sizeof(answer);
    uint8_t uidLen;

    memset(uid, 0, sizeof(*uid));

    if (command(self, cmd, sizeof(cmd), answer, &len) != PN532_OK
        || len < 2U || answer[0] != (uint8_t)(CMD_IN_LIST_PASSIVE + 1U)) {
        return PN532_ERROR;
    }
    if (answer[1] == 0U) {
        return PN532_NO_CARD; /* число найденных карт */
    }

    /* ответ: число карт, номер цели, SENS_RES(2), SEL_RES, длина UID, UID */
    if (len < 7U) {
        return PN532_ERROR;
    }
    uid->sak = answer[4];
    uidLen = answer[5];
    if (uidLen > sizeof(uid->bytes) || len < 6U + uidLen) {
        return PN532_ERROR;
    }

    uid->size = uidLen;
    memcpy(uid->bytes, &answer[6], uidLen);

    return PN532_OK;
}

/* Обмен данными с уже выбранной картой. Ответ кладётся в answer без
   служебных байт модуля: answer[0] - статус, дальше байты карты. */
static Pn532Status cardExchange(Pn532 *self, const uint8_t *data, uint8_t dataLen,
                                uint8_t *answer, uint8_t *answerLen)
{
    uint8_t cmd[24];
    uint8_t raw[32];
    uint8_t len = sizeof(raw);

    if (dataLen + 2U > sizeof(cmd)) {
        return PN532_ERROR;
    }

    cmd[0] = CMD_IN_DATA_EXCHANGE;
    cmd[1] = 0x01; /* номер цели из InListPassive target */
    memcpy(&cmd[2], data, dataLen);

    if (command(self, cmd, (uint8_t)(dataLen + 2U), raw, &len) != PN532_OK
        || len < 2U || raw[0] != (uint8_t)(CMD_IN_DATA_EXCHANGE + 1U)) {
        return PN532_ERROR;
    }
    if (raw[1] != 0x00U) {
        return PN532_DENIED; /* карта вернула ошибку */
    }

    if (len - 2U > *answerLen) {
        return PN532_ERROR;
    }
    *answerLen = (uint8_t)(len - 2U);
    memcpy(answer, &raw[2], *answerLen);

    return PN532_OK;
}

Pn532Status pn532Auth(Pn532 *self, Pn532KeyType type, uint8_t block,
                      const uint8_t key[PN532_KEY_SIZE], const Pn532Uid *uid)
{
    uint8_t cmd[12];
    uint8_t answer[4];
    uint8_t len = sizeof(answer);

    if (uid->size < 4U) {
        return PN532_ERROR;
    }

    cmd[0] = (uint8_t)type;
    cmd[1] = block;
    memcpy(&cmd[2], key, PN532_KEY_SIZE);
    memcpy(&cmd[8], &uid->bytes[uid->size - 4U], 4);

    if (cardExchange(self, cmd, sizeof(cmd), answer, &len) != PN532_OK) {
        return PN532_AUTH_FAILED;
    }

    return PN532_OK;
}

Pn532Status pn532ReadBlock(Pn532 *self, uint8_t block,
                           uint8_t data[PN532_BLOCK_SIZE])
{
    const uint8_t cmd[2] = { MF_READ, block };
    uint8_t answer[PN532_BLOCK_SIZE];
    uint8_t len = sizeof(answer);

    Pn532Status status = cardExchange(self, cmd, sizeof(cmd), answer, &len);
    if (status != PN532_OK) {
        return status;
    }
    if (len != PN532_BLOCK_SIZE) {
        return PN532_DENIED;
    }

    memcpy(data, answer, PN532_BLOCK_SIZE);

    return PN532_OK;
}

Pn532Status pn532WriteBlock(Pn532 *self, uint8_t block,
                            const uint8_t data[PN532_BLOCK_SIZE])
{
    uint8_t cmd[2U + PN532_BLOCK_SIZE];
    uint8_t answer[4];
    uint8_t len = sizeof(answer);
    bool trailer = (block < 128U) ? (block % 4U == 3U) : (block % 16U == 15U);

    /* блок производителя и блоки ключей не перезаписываются */
    if (block == 0U || trailer) {
        return PN532_DENIED;
    }

    cmd[0] = MF_WRITE;
    cmd[1] = block;
    memcpy(&cmd[2], data, PN532_BLOCK_SIZE);

    return cardExchange(self, cmd, sizeof(cmd), answer, &len);
}
