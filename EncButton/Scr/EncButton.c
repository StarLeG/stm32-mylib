#include "encbutton.h"

#include <stddef.h>
#include <string.h>

/*
    Таблица переходов квадратурного сигнала.
    Индекс: (старое состояние << 2) | новое состояние.
    Недопустимые переходы (дребезг, пропуск) дают 0.
*/
static const int8_t encTable[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

/* true, если на выводе активный (низкий) уровень */
static bool isActive(EncButtonPin p)
{
    return HAL_GPIO_ReadPin(p.port, p.pin) == GPIO_PIN_RESET;
}

/* Текущее состояние фаз: бит 1 - A, бит 0 - B (уровни на выводах) */
static uint8_t readPhases(const EncButton *self)
{
    uint8_t a = isActive(self->a) ? 0U : 1U;
    uint8_t b = isActive(self->b) ? 0U : 1U;

    return (uint8_t)((a << 1) | b);
}

static void tickEncoder(EncButton *self)
{
    uint8_t state = readPhases(self);

    if (state == self->encState) {
        return;
    }

    self->encAccum += encTable[(self->encState << 2) | state];
    self->encState = state;

    /* Щелчок засчитывается только в положении фиксации */
    bool detent = (state == 3U)
                  || (ENCBUTTON_STEPS_PER_CLICK == 2 && state == 0U);
    if (!detent) {
        return;
    }

    int8_t dir = 0;
    if (self->encAccum >= ENCBUTTON_STEPS_PER_CLICK / 2) {
        dir = 1;
    } else if (self->encAccum <= -(ENCBUTTON_STEPS_PER_CLICK / 2)) {
        dir = -1;
    }
    self->encAccum = 0;

    if (dir == 0) {
        return;
    }

    if (self->pressed) {
        self->pressedSteps += dir;
        self->rotatedWhilePressed = true;
    } else {
        self->steps += dir;
    }
}

/* Выдать накопленные клики как одиночный или двойной */
static void flushClicks(EncButton *self)
{
    if (self->clickCount == 1U) {
        self->events |= ENCBUTTON_EVENT_CLICK;
    } else if (self->clickCount >= 2U) {
        self->events |= ENCBUTTON_EVENT_DOUBLE_CLICK;
    }
    self->clickCount = 0U;
}

static void onPress(EncButton *self)
{
    self->events |= ENCBUTTON_EVENT_PRESS;
    self->holdTimer = 0U;
    self->longFired = false;
    self->rotatedWhilePressed = false;
}

static void onRelease(EncButton *self)
{
    self->events |= ENCBUTTON_EVENT_RELEASE;

    /* После удержания или поворота клик не засчитывается */
    if (self->longFired || self->rotatedWhilePressed) {
        flushClicks(self);
        return;
    }

    self->clickCount++;
    self->clickTimer = 0U;
    if (self->clickCount >= 2U) {
        flushClicks(self);
    }
}

static void tickButton(EncButton *self)
{
    bool raw = isActive(self->key);

    /* Антидребезг: уровень должен быть стабилен заданное время */
    if (raw == self->pressed) {
        self->debounceTimer = 0U;
    } else if (++self->debounceTimer >= ENCBUTTON_DEBOUNCE_MS) {
        self->debounceTimer = 0U;
        self->pressed = raw;
        if (raw) {
            onPress(self);
        } else {
            onRelease(self);
        }
    }

    if (self->pressed) {
        if (!self->longFired && !self->rotatedWhilePressed
            && ++self->holdTimer >= ENCBUTTON_LONG_PRESS_MS) {
            self->longFired = true;
            flushClicks(self); /* короткий клик перед удержанием */
            self->events |= ENCBUTTON_EVENT_LONG_PRESS;
        }
    } else if (self->clickCount > 0U
               && ++self->clickTimer >= ENCBUTTON_DOUBLE_CLICK_MS) {
        flushClicks(self);
    }
}

void encButtonInit(EncButton *self)
{
    const EncButtonPin key = { KEY_PORT, KEY };
    const EncButtonPin a = { ENC_A_PORT, ENC_A };
    const EncButtonPin b = { ENC_B_PORT, ENC_B };

    encButtonInitPins(self, key, a, b);
}

void encButtonInitPins(EncButton *self,
                       EncButtonPin key, EncButtonPin a, EncButtonPin b)
{
    if (self == NULL) {
        return;
    }

    memset(self, 0, sizeof(*self));
    self->key = key;
    self->a = a;
    self->b = b;
    self->encState = readPhases(self);
    self->initialized = true; /* строго в конце: тик может идти из прерывания */
}

void encButtonTick(EncButton *self)
{
    if (self == NULL || !self->initialized) {
        return;
    }

    tickButton(self);
    tickEncoder(self);
}

/* Атомарное чтение счетчика с обнулением */
static int16_t takeCounter(volatile int16_t *counter)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    int16_t value = *counter;
    *counter = 0;
    __set_PRIMASK(primask);

    return value;
}

int16_t encButtonGetSteps(EncButton *self)
{
    return takeCounter(&self->steps);
}

int16_t encButtonGetPressedSteps(EncButton *self)
{
    return takeCounter(&self->pressedSteps);
}

uint8_t encButtonGetEvents(EncButton *self)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint8_t events = self->events;
    self->events = ENCBUTTON_EVENT_NONE;
    __set_PRIMASK(primask);

    return events;
}

bool encButtonIsPressed(const EncButton *self)
{
    return self->pressed;
}
