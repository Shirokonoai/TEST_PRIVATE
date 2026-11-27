#ifndef __PID_H__
#define __PID_H__

#include "zf_common_typedef.h"

typedef struct
{
    /* data */
    float kp;
    float ki;
    float kd;

    float target;
    float actual;
    float out;

    float err0;
    float err1;
    float errInt;

    float outMax;
    float outMin;

    float dt;//采样时间

} PID;

void PID_Init(PID* p, float OutMax, float OutMin, float Dt);
void PID_Update(PID* p);
void PID_Reset(PID* p);

#endif