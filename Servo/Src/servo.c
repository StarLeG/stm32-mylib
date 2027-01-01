#include "servo.h"

static uint16_t clampPulse(const Servo *servo, uint16_t pulseUs)
{
    if (pulseUs < servo->minPulseUs) {
        return servo->minPulseUs;
    }
    if (pulseUs > servo->maxPulseUs) {
        return servo->maxPulseUs;
    }
    return pulseUs;
}

void servoInit(Servo *servo, TIM_HandleTypeDef *timer, uint32_t channel,
              uint16_t minPulseUs, uint16_t maxPulseUs)
{
    servo->timer = timer;
    servo->channel = channel;
    servo->minPulseUs = minPulseUs;
    servo->maxPulseUs = maxPulseUs;

    HAL_TIM_PWM_Start(timer, channel);

    /* безопасное начальное положение - середина хода */
    servoSetPulseUs(servo, (uint16_t)((minPulseUs + maxPulseUs) / 2U));
}

void servoSetAngle(Servo *servo, float angleDeg)
{
    if (angleDeg < 0.0f) {
        angleDeg = 0.0f;
    }
    if (angleDeg > 180.0f) {
        angleDeg = 180.0f;
    }

    float range = (float)(servo->maxPulseUs - servo->minPulseUs);
    uint16_t pulseUs =
        (uint16_t)((float)servo->minPulseUs + range * angleDeg / 180.0f);

    servoSetPulseUs(servo, pulseUs);
}

void servoSetPulseUs(Servo *servo, uint16_t pulseUs)
{
    __HAL_TIM_SET_COMPARE(servo->timer, servo->channel,
                          clampPulse(servo, pulseUs));
}

void servoDetach(Servo *servo)
{
    HAL_TIM_PWM_Stop(servo->timer, servo->channel);
}

void servoAttach(Servo *servo)
{
    HAL_TIM_PWM_Start(servo->timer, servo->channel);
}
