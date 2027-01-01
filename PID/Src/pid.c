#include "pid.h"

static float clamp(float value, float min, float max)
{
    if (value > max) {
        return max;
    }
    if (value < min) {
        return min;
    }
    return value;
}

void pidInit(Pid *pid, float kp, float ki, float kd, float outMin, float outMax)
{
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->outMin = outMin;
    pid->outMax = outMax;

    pidReset(pid);
}

float pidCompute(Pid *pid, float setpoint, float measurement, float dt)
{
    if (dt <= 0.0f) {
        return clamp(0.0f, pid->outMin, pid->outMax); /* некорректный период - не считаем */
    }

    float error = setpoint - measurement;

    float pTerm = pid->kp * error;

    /* anti-windup: интеграл ограничен теми же пределами, что и выход -
       он не может накопиться больше, чем способен компенсировать выход */
    pid->integral += pid->ki * error * dt;
    pid->integral = clamp(pid->integral, pid->outMin, pid->outMax);

    /* производная берётся по измерению, а не по ошибке - не даёт скачок
       ("удар") на выходе при резкой смене уставки */
    float derivative;
    if (pid->firstRun) {
        derivative = 0.0f;
        pid->firstRun = false;
    } else {
        derivative = -(measurement - pid->prevMeasurement) / dt;
    }
    float dTerm = pid->kd * derivative;

    float output = pTerm + pid->integral + dTerm;
    output = clamp(output, pid->outMin, pid->outMax);

    pid->prevMeasurement = measurement;

    return output;
}

void pidSetTunings(Pid *pid, float kp, float ki, float kd)
{
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
}

void pidSetLimits(Pid *pid, float outMin, float outMax)
{
    pid->outMin = outMin;
    pid->outMax = outMax;
    pid->integral = clamp(pid->integral, outMin, outMax);
}

void pidReset(Pid *pid)
{
    pid->integral = 0.0f;
    pid->prevMeasurement = 0.0f;
    pid->firstRun = true;
}
