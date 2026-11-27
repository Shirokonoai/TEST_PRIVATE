#include "pid.h"

void PID_Init(PID* p, float OutMax, float OutMin, float Dt)
{
    p->target = 0.0f;
    p->actual = 0.0f;
    p->out = 0.0f;

    p->err0 = 0.0f;     // previous error
    p->err1 = 0.0f;     // current error
    p->errInt = 0.0f;   // integral of error

    p->outMax = OutMax;
    p->outMin = OutMin;

    p->dt = Dt;
}

void PID_Update(PID* p)
{
    if (p->dt <= 0.0f) return;   // 防除零

    p->err0 = p->err1;
    p->err1 = p->target - p->actual;

    // 积分累加（乘 dt，量纲正确）
    p->errInt += p->err1 * p->dt;

    // 积分限幅：限制 errInt 本身，上下限 = outMax/ki
    if (p->ki != 0.0f) {
        float intMax = p->outMax / p->ki;
        float intMin = p->outMin / p->ki;
        if (p->errInt > intMax)      p->errInt = intMax;
        else if (p->errInt < intMin) p->errInt = intMin;
    } else {
        p->errInt = 0.0f;        // 纯 PD，无积分
    }

    // 输出（三项量纲一致）
    p->out = p->kp * p->err1
           + p->ki * p->errInt
           + p->kd * (p->err1 - p->err0) / p->dt;

    // 输出限幅
    if (p->out > p->outMax)      p->out = p->outMax;
    else if (p->out < p->outMin) p->out = p->outMin;
}

void PID_Reset(PID* p)
{
    p->err0 = 0.0f;
    p->err1 = 0.0f;
    p->errInt = 0.0f;

    p->out = 0.0f;
}