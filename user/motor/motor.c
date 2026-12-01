#include "motor.h"

static int8 left_direction_sign = 1;
static int8 right_direction_sign = 1;

/*  初始化电机驱动 */
void motor_init(void)
{
    gpio_init(MOTOR_L_IN_PIN1, GPO, GPIO_LOW, GPO_PUSH_PULL);
    gpio_init(MOTOR_L_IN_PIN2, GPO, GPIO_LOW, GPO_PUSH_PULL);
    gpio_init(MOTOR_R_IN_PIN1, GPO, GPIO_LOW, GPO_PUSH_PULL);
    gpio_init(MOTOR_R_IN_PIN2, GPO, GPIO_LOW, GPO_PUSH_PULL);

    pwm_init(MOTOR_PWM_L_INIT, PWM_FREC, 0); 
    pwm_init(MOTOR_PWM_R_INIT, PWM_FREC, 0);

}

/*  计数转占空比 */
static uint32 motor_counts2duty(int32 command)
{
    uint32 raw;
    uint32 duty;

    if(command > MOTOR_COUNTS_MAX) {command = MOTOR_COUNTS_MAX;}
    else if(command < -MOTOR_COUNTS_MAX) {command = -MOTOR_COUNTS_MAX;}
    raw = (uint32)(command < 0 ? -command : command);
    duty = raw * PWM_DUTY_MAX / MOTOR_COUNTS_MAX;
    return duty;
}

/* 设置一个电机PWM */
void motor_set_one(gpio_pin_enum input_1, gpio_pin_enum input_2, pwm_channel_enum pwm_channel, int32 command)
{
    if(command > 0) {
        gpio_high(input_1);
        gpio_low(input_2);
    }
    else if(command < 0) {
        gpio_low(input_1);
        gpio_high(input_2);
    }
    else {
        gpio_low(input_1);
        gpio_low(input_2);
    }

    pwm_set_duty(pwm_channel, motor_counts2duty(command));
}

/* 设置两电机PWM */
void motor_set(int32 left_command, int32 right_command)
{
    left_command *= left_direction_sign;
    right_command *= right_direction_sign;

    motor_set_one(MOTOR_L_IN_PIN1, MOTOR_L_IN_PIN2, MOTOR_PWM_L_INIT, left_command);    //左电机
    motor_set_one(MOTOR_R_IN_PIN1, MOTOR_R_IN_PIN2, MOTOR_PWM_R_INIT, right_command);   //右电机
}

/* 停止 */
void motor_stop(void)
{
    motor_set(0, 0);
}

/* 更新电机方向 */
void motor_set_direction(int8 left_direction, int8 right_direction)
{
    left_direction_sign = left_direction < 0 ? -1 : 1;
    right_direction_sign = right_direction < 0 ? -1 : 1;
}
