#include "rc522.h"

#include <string.h>

/* Регистры MFRC522 */
enum {
    REG_COMMAND = 0x01, REG_COM_IRQ = 0x04, REG_ERROR = 0x06,
    REG_STATUS2 = 0x08, REG_FIFO_DATA = 0x09, REG_FIFO_LEVEL = 0x0A,
    REG_CONTROL = 0x0C, REG_BIT_FRAMING = 0x0D, REG_COLL = 0x0E,
    REG_MODE = 0x11, REG_TX_MODE = 0x12, REG_RX_MODE = 0x13,
    REG_TX_CONTROL = 0x14, REG_TX_ASK = 0x15, REG_MOD_WIDTH = 0x24,
    REG_T_MODE = 0x2A, REG_T_PRESCALER = 0x2B,
    REG_T_RELOAD_H = 0x2C, REG_T_RELOAD_L = 0x2D, REG_VERSION = 0x37
};

/* Команды микросхемы */
enum { CMD_IDLE = 0x00, CMD_TRANSCEIVE = 0x0C,
       CMD_AUTHENT = 0x0E, CMD_SOFT_RESET = 0x0F };

#define SPI_TIMEOUT_MS   10U
#define CARD_TIMEOUT_MS  40U
#define MIFARE_ACK       0x0AU

static void chipSelect(bool active)
{
    HAL_GPIO_WritePin(RC522_CS_PORT, RC522_CS_PIN,
                      active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void writeReg(Rc522 *self, uint8_t reg, uint8_t value)
{
    uint8_t tx[2] = { (uint8_t)((reg << 1) & 0x7E), value };

    chipSelect(true);
    HAL_SPI_Transmit(self->spi, tx, 2, SPI_TIMEOUT_MS);
    chipSelect(false);
}

static uint8_t readReg(Rc522 *self, uint8_t reg)
{
    uint8_t tx[2] = { (uint8_t)(((reg << 1) & 0x7E) | 0x80), 0 };
    uint8_t rx[2] = { 0, 0 };

    chipSelect(true);
    HAL_SPI_TransmitReceive(self->spi, tx, rx, 2, SPI_TIMEOUT_MS);
    chipSelect(false);

    return rx[1];
}

/* Контрольная сумма CRC_A по ISO 14443 */
static void calcCrc(const uint8_t *data, uint8_t len, uint8_t crc[2])
{
    uint16_t value = 0x6363;

    for (uint8_t i = 0; i < len; i++) {
        uint8_t b = (uint8_t)(data[i] ^ (value & 0xFF));
        b ^= (uint8_t)(b << 4);
        value = (uint16_t)((value >> 8) ^ (b << 8) ^ (b << 3) ^ (b >> 4));
    }
    crc[0] = (uint8_t)(value & 0xFF);
    crc[1] = (uint8_t)(value >> 8);
}

/*
    Выполнить обмен с картой.
    txBits - число бит в последнем байте (0 - все 8).
    rxLen на входе - размер буфера, на выходе - число принятых байт.
    rxBits - число значащих бит в последнем принятом байте.
*/
static Rc522Status exchange(Rc522 *self, uint8_t cmd,
                            const uint8_t *tx, uint8_t txLen, uint8_t txBits,
                            uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits)
{
    uint8_t doneMask = (cmd == CMD_AUTHENT) ? 0x10 : 0x30;

    writeReg(self, REG_COMMAND, CMD_IDLE);
    writeReg(self, REG_COM_IRQ, 0x7F);      /* сброс флагов */
    writeReg(self, REG_FIFO_LEVEL, 0x80);   /* очистка FIFO */
    for (uint8_t i = 0; i < txLen; i++) {
        writeReg(self, REG_FIFO_DATA, tx[i]);
    }
    writeReg(self, REG_BIT_FRAMING, txBits);
    writeReg(self, REG_COMMAND, cmd);
    if (cmd == CMD_TRANSCEIVE) {
        writeReg(self, REG_BIT_FRAMING, (uint8_t)(0x80 | txBits));
    }

    uint32_t start = HAL_GetTick();
    for (;;) {
        uint8_t irq = readReg(self, REG_COM_IRQ);
        if (irq & doneMask) {
            break;
        }
        if ((irq & 0x01) || HAL_GetTick() - start > CARD_TIMEOUT_MS) {
            return RC522_NO_CARD;
        }
    }

    /* переполнение, коллизия, четность, протокол */
    if (readReg(self, REG_ERROR) & 0x1B) {
        return RC522_ERROR;
    }

    if (rx != NULL && rxLen != NULL) {
        uint8_t count = readReg(self, REG_FIFO_LEVEL);
        if (count > *rxLen) {
            return RC522_ERROR;
        }
        *rxLen = count;
        for (uint8_t i = 0; i < count; i++) {
            rx[i] = readReg(self, REG_FIFO_DATA);
        }
        if (rxBits != NULL) {
            *rxBits = readReg(self, REG_CONTROL) & 0x07;
        }
    }

    return RC522_OK;
}

/* Отправить кадр с CRC и дождаться подтверждения MIFARE */
static Rc522Status sendWithAck(Rc522 *self, const uint8_t *data, uint8_t len)
{
    uint8_t frame[RC522_BLOCK_SIZE + 2];
    uint8_t ack = 0;
    uint8_t ackLen = 1;
    uint8_t bits = 0;

    memcpy(frame, data, len);
    calcCrc(frame, len, &frame[len]);

    Rc522Status status = exchange(self, CMD_TRANSCEIVE, frame,
                                  (uint8_t)(len + 2), 0, &ack, &ackLen, &bits);
    if (status != RC522_OK) {
        return status;
    }
    if (ackLen != 1 || bits != 4) {
        return RC522_ERROR;
    }

    return ((ack & 0x0F) == MIFARE_ACK) ? RC522_OK : RC522_DENIED;
}

Rc522Status rc522Init(Rc522 *self, SPI_HandleTypeDef *spi)
{
    self->spi = spi;
    chipSelect(false);

    /* аппаратный и программный сброс */
    HAL_GPIO_WritePin(RC522_RST_PORT, RC522_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(RC522_RST_PORT, RC522_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(50);
    writeReg(self, REG_COMMAND, CMD_SOFT_RESET);
    HAL_Delay(50);

    writeReg(self, REG_TX_MODE, 0x00);
    writeReg(self, REG_RX_MODE, 0x00);
    writeReg(self, REG_MOD_WIDTH, 0x26);

    /* таймаут ответа карты около 25 мс */
    writeReg(self, REG_T_MODE, 0x80);
    writeReg(self, REG_T_PRESCALER, 0xA9);
    writeReg(self, REG_T_RELOAD_H, 0x03);
    writeReg(self, REG_T_RELOAD_L, 0xE8);

    writeReg(self, REG_TX_ASK, 0x40);  /* модуляция 100% ASK */
    writeReg(self, REG_MODE, 0x3D);    /* начальное значение CRC 0x6363 */
    writeReg(self, REG_TX_CONTROL,     /* включить антенну */
             (uint8_t)(readReg(self, REG_TX_CONTROL) | 0x03));

    uint8_t version = rc522GetVersion(self);

    return (version == 0x00 || version == 0xFF) ? RC522_ERROR : RC522_OK;
}

uint8_t rc522GetVersion(Rc522 *self)
{
    return readReg(self, REG_VERSION);
}

Rc522Status rc522ReadCard(Rc522 *self, Rc522Uid *uid)
{
    static const uint8_t levels[3] = { 0x93, 0x95, 0x97 };
    const uint8_t reqa = 0x26;
    uint8_t atqa[2];
    uint8_t len = sizeof(atqa);

    memset(uid, 0, sizeof(*uid));
    writeReg(self, REG_STATUS2, 0x00); /* выключить шифрование */
    writeReg(self, REG_COLL, (uint8_t)(readReg(self, REG_COLL) & 0x7F));

    /* запрос: есть ли новая карта */
    if (exchange(self, CMD_TRANSCEIVE, &reqa, 1, 7, atqa, &len, NULL)
        != RC522_OK) {
        return RC522_NO_CARD;
    }

    for (uint8_t level = 0; level < 3; level++) {
        uint8_t frame[9] = { levels[level], 0x20 };
        uint8_t part[5];
        len = sizeof(part);

        /* антиколлизия: 4 байта UID и контрольный байт */
        if (exchange(self, CMD_TRANSCEIVE, frame, 2, 0, part, &len, NULL)
                != RC522_OK
            || len != 5
            || (part[0] ^ part[1] ^ part[2] ^ part[3]) != part[4]) {
            return RC522_ERROR;
        }

        /* выбор карты */
        uint8_t sak[3];
        len = sizeof(sak);
        frame[1] = 0x70;
        memcpy(&frame[2], part, 5);
        calcCrc(frame, 7, &frame[7]);
        if (exchange(self, CMD_TRANSCEIVE, frame, 9, 0, sak, &len, NULL)
                != RC522_OK
            || len != 3) {
            return RC522_ERROR;
        }

        bool more = (sak[0] & 0x04) != 0;
        uint8_t skip = more ? 1 : 0; /* пропустить метку каскада 0x88 */
        memcpy(&uid->bytes[uid->size], &part[skip], 4U - skip);
        uid->size = (uint8_t)(uid->size + 4U - skip);

        if (!more) {
            uid->sak = sak[0];
            return RC522_OK;
        }
    }

    return RC522_ERROR;
}

Rc522Status rc522Auth(Rc522 *self, Rc522KeyType type, uint8_t block,
                      const uint8_t key[RC522_KEY_SIZE], const Rc522Uid *uid)
{
    uint8_t frame[12];

    if (uid->size < 4) {
        return RC522_ERROR;
    }

    frame[0] = (uint8_t)type;
    frame[1] = block;
    memcpy(&frame[2], key, RC522_KEY_SIZE);
    memcpy(&frame[8], &uid->bytes[uid->size - 4], 4);

    Rc522Status status = exchange(self, CMD_AUTHENT, frame, sizeof(frame),
                                  0, NULL, NULL, NULL);

    /* бит MFCrypto1On: шифрование включилось */
    if (status != RC522_OK || !(readReg(self, REG_STATUS2) & 0x08)) {
        return RC522_AUTH_FAILED;
    }

    return RC522_OK;
}

Rc522Status rc522ReadBlock(Rc522 *self, uint8_t block,
                           uint8_t data[RC522_BLOCK_SIZE])
{
    uint8_t frame[4] = { 0x30, block };
    uint8_t answer[RC522_BLOCK_SIZE + 2];
    uint8_t len = sizeof(answer);
    uint8_t crc[2];

    calcCrc(frame, 2, &frame[2]);

    Rc522Status status = exchange(self, CMD_TRANSCEIVE, frame, sizeof(frame),
                                  0, answer, &len, NULL);
    if (status != RC522_OK) {
        return status;
    }
    if (len != sizeof(answer)) {
        return RC522_DENIED;
    }

    calcCrc(answer, RC522_BLOCK_SIZE, crc);
    if (memcmp(crc, &answer[RC522_BLOCK_SIZE], 2) != 0) {
        return RC522_ERROR;
    }
    memcpy(data, answer, RC522_BLOCK_SIZE);

    return RC522_OK;
}

Rc522Status rc522WriteBlock(Rc522 *self, uint8_t block,
                            const uint8_t data[RC522_BLOCK_SIZE])
{
    /* блок производителя и блоки ключей не перезаписываются */
    bool trailer = (block < 128) ? (block % 4 == 3) : (block % 16 == 15);
    if (block == 0 || trailer) {
        return RC522_DENIED;
    }

    const uint8_t cmd[2] = { 0xA0, block };
    Rc522Status status = sendWithAck(self, cmd, sizeof(cmd));
    if (status != RC522_OK) {
        return status;
    }

    return sendWithAck(self, data, RC522_BLOCK_SIZE);
}

/*
    Разблокировать "магическую" карту (Gen1a/CUID) для записи без авторизации.
    Обычные карты на эти команды не отвечают.
*/
static Rc522Status magicUnlock(Rc522 *self)
{
    const uint8_t cmd1 = 0x40;
    const uint8_t cmd2 = 0x43;
    uint8_t ack = 0;
    uint8_t len = 1;
    uint8_t bits = 0;

    /* первая команда - короткий кадр, 7 бит, ответ 4 бита (ACK) */
    Rc522Status status = exchange(self, CMD_TRANSCEIVE, &cmd1, 1, 7,
                                  &ack, &len, &bits);
    if (status != RC522_OK || bits != 4 || (ack & 0x0F) != MIFARE_ACK) {
        return RC522_DENIED;
    }

    /* вторая команда - полный байт */
    len = 1;
    status = exchange(self, CMD_TRANSCEIVE, &cmd2, 1, 8, &ack, &len, &bits);
    if (status != RC522_OK || bits != 4 || (ack & 0x0F) != MIFARE_ACK) {
        return RC522_DENIED;
    }

    return RC522_OK;
}

Rc522Status rc522WriteUid(Rc522 *self, const uint8_t uid[4], uint8_t sak)
{
    uint8_t block0[RC522_BLOCK_SIZE];
    const uint8_t writeCmd[2] = { 0xA0, 0x00 }; /* запись блока 0 */

    Rc522Status status = magicUnlock(self);
    if (status != RC522_OK) {
        return status;
    }

    block0[0] = uid[0];
    block0[1] = uid[1];
    block0[2] = uid[2];
    block0[3] = uid[3];
    block0[4] = (uint8_t)(uid[0] ^ uid[1] ^ uid[2] ^ uid[3]); /* BCC */
    block0[5] = sak;
    block0[6] = 0x04; /* ATQA, типовое значение для Mifare Classic */
    block0[7] = 0x00;
    memset(&block0[8], 0xFF, RC522_BLOCK_SIZE - 8U); /* данные изготовителя */

    status = sendWithAck(self, writeCmd, sizeof(writeCmd));
    if (status != RC522_OK) {
        return status;
    }

    return sendWithAck(self, block0, RC522_BLOCK_SIZE);
}

void rc522Halt(Rc522 *self)
{
    uint8_t frame[4] = { 0x50, 0x00 };

    calcCrc(frame, 2, &frame[2]);
    /* карта на HALT не отвечает, результат не проверяется */
    (void)exchange(self, CMD_TRANSCEIVE, frame, sizeof(frame),
                   0, NULL, NULL, NULL);

    writeReg(self, REG_STATUS2,
             (uint8_t)(readReg(self, REG_STATUS2) & ~0x08));
}