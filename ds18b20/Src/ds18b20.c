#include "ds18b20.h"

#define CMD_SEARCH_ROM       0xF0U
#define CMD_MATCH_ROM        0x55U
#define CMD_SKIP_ROM         0xCCU
#define CMD_CONVERT_T        0x44U
#define CMD_WRITE_SCRATCHPAD 0x4EU
#define CMD_READ_SCRATCHPAD  0xBEU

/* ---------- Низкий уровень: прямая работа с регистрами GPIO ----------
   Переключений направления на шине 1-Wire очень много (на каждый бит),
   поэтому используем MODER/BSRR/IDR напрямую, а не HAL_GPIO_Init(),
   который для этого слишком медленный и даёт заметную задержку на
   пересчёт регистров при каждом вызове. */

static void driveLow(Ds18b20Bus *bus)
{
    bus->port->BSRR = (uint32_t)bus->pin << 16; /* сброс через BSRR - атомарно */
    bus->port->MODER = (bus->port->MODER & ~(3UL << bus->pinShift))
                      | (1UL << bus->pinShift); /* режим "выход" */
}

static void releaseLine(Ds18b20Bus *bus)
{
    bus->port->MODER &= ~(3UL << bus->pinShift); /* режим "вход" - линию
                                                     поднимет резистор */
}

static GPIO_PinState readLine(Ds18b20Bus *bus)
{
    return ((bus->port->IDR & bus->pin) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

static void delayUs(Ds18b20Bus *bus, uint16_t us)
{
    __HAL_TIM_SET_COUNTER(bus->timer, 0);
    while (__HAL_TIM_GET_COUNTER(bus->timer) < us) {
        /* ждём */
    }
}

/* ---------- Слоты 1-Wire (времена по даташиту DS18B20, с запасом) ---------- */

static DsStatus resetPulse(Ds18b20Bus *bus)
{
    driveLow(bus);
    delayUs(bus, 480U); /* сброс - не меньше 480 мкс */
    releaseLine(bus);
    delayUs(bus, 70U);  /* ждём начала presence-импульса (датчик отвечает
                           через 15-60 мкс) */

    GPIO_PinState presence = readLine(bus);

    delayUs(bus, 410U); /* остаток слота - суммарно не меньше 480 мкс
                            после освобождения линии */

    return (presence == GPIO_PIN_RESET) ? DS_OK : DS_NO_DEVICE;
}

static void writeBit(Ds18b20Bus *bus, uint8_t bit)
{
    driveLow(bus);
    if (bit != 0U) {
        delayUs(bus, 6U);  /* короткий импульс - логическая 1 */
        releaseLine(bus);
        delayUs(bus, 64U); /* остаток слота плюс восстановление линии */
    } else {
        delayUs(bus, 60U); /* держим低 весь слот - логический 0 */
        releaseLine(bus);
        delayUs(bus, 10U); /* восстановление линии перед следующим слотом */
    }
}

static uint8_t readBit(Ds18b20Bus *bus)
{
    uint8_t bit;

    driveLow(bus);
    delayUs(bus, 3U); /* инициируем слот чтения коротким импульсом */
    releaseLine(bus);
    delayUs(bus, 9U); /* читаем в окне достоверности (датчик держит低
                          подольше, если бит - 0) */

    bit = (readLine(bus) == GPIO_PIN_SET) ? 1U : 0U;

    delayUs(bus, 53U); /* остаток слота - суммарно не меньше 60 мкс */

    return bit;
}

static void writeByte(Ds18b20Bus *bus, uint8_t byte)
{
    for (uint8_t i = 0; i < 8U; i++) {
        writeBit(bus, (uint8_t)(byte & 0x01U));
        byte = (uint8_t)(byte >> 1);
    }
}

static uint8_t readByte(Ds18b20Bus *bus)
{
    uint8_t byte = 0;

    for (uint8_t i = 0; i < 8U; i++) {
        byte = (uint8_t)(byte >> 1);
        if (readBit(bus) != 0U) {
            byte |= 0x80U;
        }
    }

    return byte;
}

/* CRC8 Dallas/Maxim (полином x^8+x^5+x^4+1, инвертированный, старт с 0) */
static uint8_t crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0;

    for (uint8_t i = 0; i < len; i++) {
        uint8_t inByte = data[i];

        for (uint8_t b = 0; b < 8U; b++) {
            uint8_t mix = (uint8_t)((crc ^ inByte) & 0x01U);

            crc = (uint8_t)(crc >> 1);
            if (mix != 0U) {
                crc = (uint8_t)(crc ^ 0x8CU);
            }
            inByte = (uint8_t)(inByte >> 1);
        }
    }

    return crc;
}

/* Сброс линии + выбор устройства: rom == NULL - команда SKIP ROM (все
   устройства сразу), иначе MATCH ROM - адресация одного по его коду */
static DsStatus selectDevice(Ds18b20Bus *bus, const uint8_t rom[8])
{
    DsStatus status = resetPulse(bus);

    if (status != DS_OK) {
        return status;
    }

    if (rom == NULL) {
        writeByte(bus, CMD_SKIP_ROM);
    } else {
        writeByte(bus, CMD_MATCH_ROM);
        for (uint8_t i = 0; i < 8U; i++) {
            writeByte(bus, rom[i]);
        }
    }

    return DS_OK;
}

/* Один шаг классического алгоритма поиска ROM-кодов на шине 1-Wire
   (алгоритм Maxim/Dallas: бинарный поиск с разрешением коллизий по
   парам комплементарных бит). Находит следующий по порядку ROM-код. */
static bool searchOne(Ds18b20Bus *bus, uint8_t *romNo,
                      uint8_t *lastDiscrepancy, bool *lastDeviceFlag)
{
    uint8_t idBitNumber = 1;
    uint8_t lastZero = 0;
    uint8_t romByteNumber = 0;
    uint8_t romByteMask = 1;
    bool searchResult = false;

    if (*lastDeviceFlag) {
        return false; /* прошлый поиск уже дошёл до последнего устройства */
    }

    if (resetPulse(bus) != DS_OK) {
        *lastDiscrepancy = 0;
        *lastDeviceFlag = false;
        return false; /* на линии никого нет */
    }

    writeByte(bus, CMD_SEARCH_ROM);

    do {
        uint8_t idBit = readBit(bus);
        uint8_t cmpIdBit = readBit(bus);
        uint8_t searchDirection;

        if (idBit == 1U && cmpIdBit == 1U) {
            break; /* на этом шаге никто не ответил */
        }

        if (idBit != cmpIdBit) {
            searchDirection = idBit; /* все устройства согласны в этом бите */
        } else {
            /* idBit==0 && cmpIdBit==0 - на линии есть и 0, и 1 (коллизия) */
            if (idBitNumber == *lastDiscrepancy) {
                searchDirection = 1U;
            } else if (idBitNumber > *lastDiscrepancy) {
                searchDirection = 0U;
            } else {
                searchDirection =
                    ((romNo[romByteNumber] & romByteMask) != 0U) ? 1U : 0U;
            }

            if (searchDirection == 0U) {
                lastZero = idBitNumber;
            }
        }

        if (searchDirection == 1U) {
            romNo[romByteNumber] |= romByteMask;
        } else {
            romNo[romByteNumber] &= (uint8_t)~romByteMask;
        }

        writeBit(bus, searchDirection);

        idBitNumber++;
        romByteMask = (uint8_t)(romByteMask << 1);
        if (romByteMask == 0U) {
            romByteNumber++;
            romByteMask = 1;
        }
    } while (romByteNumber < 8U);

    if (idBitNumber > 64U) {
        *lastDiscrepancy = lastZero;
        if (*lastDiscrepancy == 0U) {
            *lastDeviceFlag = true; /* больше развилок не было - это последнее */
        }
        searchResult = true;
    }

    return searchResult;
}

void ds18b20Init(Ds18b20Bus *bus, TIM_HandleTypeDef *timer,
                 GPIO_TypeDef *port, uint16_t pin)
{
    uint32_t position = 0;

    while ((pin & (1U << position)) == 0U) {
        position++;
    }

    bus->timer = timer;
    bus->port = port;
    bus->pin = pin;
    bus->pinShift = position * 2U;

    releaseLine(bus); /* в покое линия должна быть на входе */
}

uint8_t ds18b20Search(Ds18b20Bus *bus, uint8_t romCodes[][8], uint8_t maxCount)
{
    uint8_t romNo[8] = { 0 };
    uint8_t lastDiscrepancy = 0;
    bool lastDeviceFlag = false;
    uint8_t found = 0;

    __disable_irq();

    while (found < maxCount) {
        if (!searchOne(bus, romNo, &lastDiscrepancy, &lastDeviceFlag)) {
            break;
        }
        if (crc8(romNo, 7U) == romNo[7]) { /* отбрасываем битые коды */
            for (uint8_t i = 0; i < 8U; i++) {
                romCodes[found][i] = romNo[i];
            }
            found++;
        }
        if (lastDeviceFlag) {
            break;
        }
    }

    __enable_irq();

    return found;
}

DsStatus ds18b20StartConvert(Ds18b20Bus *bus, const uint8_t rom[8])
{
    __disable_irq();
    DsStatus status = selectDevice(bus, rom);
    if (status == DS_OK) {
        writeByte(bus, CMD_CONVERT_T);
    }
    __enable_irq();

    return status;
}

DsStatus ds18b20ReadTemperature(Ds18b20Bus *bus, const uint8_t rom[8],
                                float *temperature)
{
    uint8_t scratch[9];

    __disable_irq();
    DsStatus status = selectDevice(bus, rom);
    if (status != DS_OK) {
        __enable_irq();
        return status;
    }

    writeByte(bus, CMD_READ_SCRATCHPAD);
    for (uint8_t i = 0; i < 9U; i++) {
        scratch[i] = readByte(bus);
    }
    __enable_irq();

    if (crc8(scratch, 8U) != scratch[8]) {
        return DS_CRC_ERROR;
    }

    int16_t raw = (int16_t)(((uint16_t)scratch[1] << 8) | scratch[0]);
    *temperature = (float)raw / 16.0f; /* формула одна для любого разрешения */

    return DS_OK;
}

DsStatus ds18b20ReadOne(Ds18b20Bus *bus, float *temperature)
{
    DsStatus status = ds18b20StartConvert(bus, NULL);

    if (status != DS_OK) {
        return status;
    }

    HAL_Delay(ds18b20ConversionTimeMs(12U)); /* разрешение по умолчанию - 12 бит */

    return ds18b20ReadTemperature(bus, NULL, temperature);
}

DsStatus ds18b20SetResolution(Ds18b20Bus *bus, const uint8_t rom[8],
                              uint8_t bits)
{
    uint8_t scratch[9];
    uint8_t config;

    switch (bits) {
    case 9U:  config = 0x1FU; break;
    case 10U: config = 0x3FU; break;
    case 11U: config = 0x5FU; break;
    case 12U: config = 0x7FU; break;
    default:  return DS_INVALID_PARAM;
    }

    /* читаем текущий scratchpad, чтобы не затереть TH/TL (байты 2 и 3) */
    __disable_irq();
    DsStatus status = selectDevice(bus, rom);
    if (status != DS_OK) {
        __enable_irq();
        return status;
    }
    writeByte(bus, CMD_READ_SCRATCHPAD);
    for (uint8_t i = 0; i < 9U; i++) {
        scratch[i] = readByte(bus);
    }
    __enable_irq();

    if (crc8(scratch, 8U) != scratch[8]) {
        return DS_CRC_ERROR;
    }

    __disable_irq();
    status = selectDevice(bus, rom);
    if (status != DS_OK) {
        __enable_irq();
        return status;
    }
    writeByte(bus, CMD_WRITE_SCRATCHPAD);
    writeByte(bus, scratch[2]); /* TH - оставляем как было */
    writeByte(bus, scratch[3]); /* TL - оставляем как было */
    writeByte(bus, config);
    __enable_irq();

    return DS_OK;
}

uint16_t ds18b20ConversionTimeMs(uint8_t bits)
{
    switch (bits) {
    case 9U:  return 94U;
    case 10U: return 188U;
    case 11U: return 375U;
    case 12U:
    default:  return 750U;
    }
}
