#include "button.h"

static bool readRaw(const Button *btn)
{
    bool isLow = (HAL_GPIO_ReadPin(btn->port, btn->pin) == GPIO_PIN_RESET);

    return btn->activeLow ? isLow : !isLow;
}

void buttonInit(Button *btn, GPIO_TypeDef *port, uint16_t pin, bool activeLow)
{
    btn->port = port;
    btn->pin = pin;
    btn->activeLow = activeLow;

    btn->rawPressed = false;
    btn->pressed = false;
    btn->longSent = false;
    btn->clickCount = 0;
    btn->rawChangeTime = HAL_GetTick();
    btn->pressTime = 0;
    btn->releaseTime = HAL_GetTick();
    btn->events = 0;
}

void buttonTick(Button *btn)
{
    uint32_t now = HAL_GetTick();
    bool raw = readRaw(btn);

    if (raw != btn->rawPressed) {
        btn->rawPressed = raw;
        btn->rawChangeTime = now;
    }

    /* переносим физическое состояние в "признанное" только после того,
       как оно продержалось стабильным BUTTON_DEBOUNCE_MS - антидребезг */
    if ((uint32_t)(now - btn->rawChangeTime) >= BUTTON_DEBOUNCE_MS
        && btn->rawPressed != btn->pressed) {
        btn->pressed = btn->rawPressed;

        if (btn->pressed) {
            btn->pressTime = now;
            btn->longSent = false;
            btn->events |= BUTTON_EVENT_PRESS;
        } else {
            btn->releaseTime = now;
            btn->events |= BUTTON_EVENT_RELEASE;

            if (!btn->longSent) {
                btn->clickCount++; /* считаем клик, только если не было
                                       долгого нажатия перед отпусканием */
            }
        }
    }

    /* долгое нажатие - пока кнопка ещё удерживается */
    if (btn->pressed && !btn->longSent
        && (uint32_t)(now - btn->pressTime) >= BUTTON_LONG_MS) {
        btn->longSent = true;
        btn->events |= BUTTON_EVENT_LONG_PRESS;
        btn->clickCount = 0; /* долгое нажатие - не клик */
    }

    /* если после отпускания прошла пауза BUTTON_DOUBLE_MS и второго
       клика не случилось - выдаём накопленный клик/двойной клик */
    if (!btn->pressed && btn->clickCount > 0U
        && (uint32_t)(now - btn->releaseTime) >= BUTTON_DOUBLE_MS) {
        if (btn->clickCount >= 2U) {
            btn->events |= BUTTON_EVENT_DOUBLE_CLICK;
        } else {
            btn->events |= BUTTON_EVENT_CLICK;
        }
        btn->clickCount = 0;
    }
}

uint8_t buttonGetEvents(Button *btn)
{
    __disable_irq();
    uint8_t events = btn->events;
    btn->events = 0;
    __enable_irq();

    return events;
}

bool buttonIsPressed(const Button *btn)
{
    return btn->pressed;
}
