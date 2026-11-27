#ifndef __MOTOR_H__
#define __MOTOR_H__

#include "zf_common_headfile.h"

#define MOTOR_L_IN_PIN1 (B13)                       //左电机方向
#define MOTOR_L_IN_PIN2 (B12)
#define MOTOR_R_IN_PIN1 (B16)                       //右电机方向
#define MOTOR_R_IN_PIN2 (B15)

#define MOTOR_PWM_L_INIT (PWM_TIM_G0_CH0_A12)       //左电机PWM
#define MOTOR_PWM_R_INIT (PWM_TIM_G0_CH1_A13)       //右电机PWM
#define PWM_FREC (20000)                            //PWM频率

#define MOTOR_COUNTS_MAX (2000)                     //电机最大计数值

void motor_init(void);
static uint32 motor_counts2duty(int32 command);
void motor_set_one(gpio_pin_enum input_1, gpio_pin_enum input_2, pwm_channel_enum pwm_channel, int32 command);
void motor_set(int32 left_command, int32 right_command);
void motor_set_direction(int8 left_direction, int8 right_direction);
void motor_stop(void);
float dif_speed(void);

#endif