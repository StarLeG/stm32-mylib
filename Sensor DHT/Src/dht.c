#include "dht.h"

/* Порог длительности высокого уровня, отделяющий бит 0 (~26-28 мкс)
   от бита 1 (~70 мкс) */
#define BIT_THRESHOLD_US 40U

/* Предельное время ожидания любого перехода уровня - с большим запасом
   (даташит описывает интервалы не больше ~90 мкс) */
#define WAIT_TIMEOUT_US 150U

#define TIMEOUT_MARK 0xFFFFU

static void setOutputLow(Dht *dht)
{
    GPIO_InitTypeDef init = { 0 };

    init.Pin = dht->pin;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(dht->port, &init);

    HAL_GPIO_WritePin(dht->port, dht->pin, GPIO_PIN_RESET);
}

static void setInput(Dht *dht)
{
    GPIO_InitTypeDef init = { 0 };

    init.Pin = dht->pin;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_PULLUP; /* подстраховка, если нет внешнего резистора */
    HAL_GPIO_Init(dht->port, &init);
}

/* Сбросить счётчик таймера и ждать, пока вход не примет нужный уровень.
   Возвращает время ожидания в мкс, либо TIMEOUT_MARK при превышении timeoutUs. */
static uint16_t waitForLevel(Dht *dht, GPIO_PinState level, uint16_t timeoutUs)
{
    __HAL_TIM_SET_COUNTER(dht->timer, 0);

    while (HAL_GPIO_ReadPin(dht->port, dht->pin) != level) {
        if (__HAL_TIM_GET_COUNTER(dht->timer) > timeoutUs) {
            return TIMEOUT_MARK;
        }
    }

    return (uint16_t)__HAL_TIM_GET_COUNTER(dht->timer);
}

void dhtInit(Dht *dht, TIM_HandleTypeDef *timer, GPIO_TypeDef *port,
            uint16_t pin, DhtType type)
{
    dht->timer = timer;
    dht->port = port;
    dht->pin = pin;
    dht->type = type;

    setInput(dht); /* в покое линия должна быть на входе (её держит резистор) */
}

DhtStatus dhtRead(Dht *dht, float *humidity, float *temperature)
{
    uint8_t data[5] = { 0 };

    /* 1. стартовый сигнал: тянем линию вниз не меньше 18-19 мс - это
       достаточно и для DHT11 (минимум 18 мс), и для DHT22/DHT21
       (минимум 1 мс). Длинная пауза, миллисекундная точность тут не важна. */
    setOutputLow(dht);
    HAL_Delay(19);

    /* 2. отпускаем линию - дальше критично по времени, прерывания мешают */
    __disable_irq();
    setInput(dht);

    /* 3. ждём отклик датчика: низкий ~80 мкс, затем высокий ~80 мкс */
    if (waitForLevel(dht, GPIO_PIN_RESET, WAIT_TIMEOUT_US) == TIMEOUT_MARK) {
        __enable_irq();
        return DHT_TIMEOUT; /* датчик не отозвался вовсе */
    }
    if (waitForLevel(dht, GPIO_PIN_SET, WAIT_TIMEOUT_US) == TIMEOUT_MARK) {
        __enable_irq();
        return DHT_TIMEOUT;
    }
    if (waitForLevel(dht, GPIO_PIN_RESET, WAIT_TIMEOUT_US) == TIMEOUT_MARK) {
        __enable_irq();
        return DHT_TIMEOUT; /* конец отклика - начало первого бита */
    }

    /* 4. читаем 40 бит (5 байт данных) */
    for (uint8_t i = 0; i < 40U; i++) {
        /* каждый бит начинается с низкого уровня ~50 мкс */
        if (waitForLevel(dht, GPIO_PIN_SET, WAIT_TIMEOUT_US) == TIMEOUT_MARK) {
            __enable_irq();
            return DHT_TIMEOUT;
        }

        /* длительность высокого уровня решает, это 0 или 1 */
        uint16_t highTime = waitForLevel(dht, GPIO_PIN_RESET, WAIT_TIMEOUT_US);
        if (highTime == TIMEOUT_MARK) {
            __enable_irq();
            return DHT_TIMEOUT;
        }

        data[i / 8U] = (uint8_t)(data[i / 8U] << 1);
        if (highTime > BIT_THRESHOLD_US) {
            data[i / 8U] |= 1U;
        }
    }

    __enable_irq();

    /* 5. проверка контрольной суммы (сумма первых 4 байт по модулю 256) */
    uint8_t sum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (sum != data[4]) {
        return DHT_CHECKSUM_ERROR;
    }

    /* 6. перевод в физические величины - формат зависит от типа датчика */
    if (dht->type == DHT_TYPE_DHT11) {
        *humidity = (float)data[0] + (float)data[1] / 10.0f;
        *temperature = (float)data[2] + (float)data[3] / 10.0f;
    } else {
        uint16_t rawHumidity = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
        int16_t rawTemp =
            (int16_t)(((uint16_t)(data[2] & 0x7FU) << 8) | data[3]);

        *humidity = (float)rawHumidity / 10.0f;
        *temperature = (float)rawTemp / 10.0f;
        if ((data[2] & 0x80U) != 0U) {
            *temperature = -*temperature; /* старший бит - знак температуры */
        }
    }

    return DHT_OK;
}
