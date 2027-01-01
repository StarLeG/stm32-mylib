#include "pwm_relay.h"

static void writeRelay(PwmRelay *relay, bool on)
{
    GPIO_PinState state;

    if (relay->activeHigh) {
        state = on ? GPIO_PIN_SET : GPIO_PIN_RESET;
    } else {
        state = on ? GPIO_PIN_RESET : GPIO_PIN_SET;
    }

    HAL_GPIO_WritePin(relay->port, relay->pin, state);
}

void pwmRelayInit(PwmRelay *relay, GPIO_TypeDef *port, uint16_t pin,
                  bool activeHigh, uint32_t periodMs, uint32_t minPulseMs)
{
    relay->port = port;
    relay->pin = pin;
    relay->activeHigh = activeHigh;
    relay->periodMs = periodMs;
    relay->minPulseMs = minPulseMs;
    relay->dutyPercent = 0.0f;
    relay->cycleStartTick = HAL_GetTick();

    writeRelay(relay, false); /* изначально выключено */
}

void pwmRelaySetDuty(PwmRelay *relay, float dutyPercent)
{
    if (dutyPercent < 0.0f) {
        dutyPercent = 0.0f;
    }
    if (dutyPercent > 100.0f) {
        dutyPercent = 100.0f;
    }

    if (relay->minPulseMs > 0U && relay->periodMs > 0U) {
        float minPercent =
            (float)relay->minPulseMs * 100.0f / (float)relay->periodMs;

        if (dutyPercent > 0.0f && dutyPercent < minPercent) {
            /* включение было бы короче, чем реле способно надёжно
               отработать - не дёргаем его, держим выключенным */
            dutyPercent = 0.0f;
        } else if (dutyPercent < 100.0f
                   && dutyPercent > (100.0f - minPercent)) {
            /* то же самое для выключения - держим включённым */
            dutyPercent = 100.0f;
        }
    }

    relay->dutyPercent = dutyPercent;
}

void pwmRelayUpdate(PwmRelay *relay)
{
    uint32_t now = HAL_GetTick();
    uint32_t elapsed = (uint32_t)(now - relay->cycleStartTick);

    if (elapsed >= relay->periodMs) {
        relay->cycleStartTick = now;
        elapsed = 0;
    }

    uint32_t onTimeMs =
        (uint32_t)((float)relay->periodMs * relay->dutyPercent / 100.0f);

    writeRelay(relay, elapsed < onTimeMs);
}
