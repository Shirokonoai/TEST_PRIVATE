#ifndef __ENCODER_H__
#define __ENCODER_H__

#include "zf_common_headfile.h"
#define PI (3.1415926535f)          //圆周率

#define ENCODER_LA_PIN (B8)         //左编码机A相 
#define ENCODER_LB_PIN (B9)         //左编码机B相
#define ENCODER_RA_PIN (B1)         //右编码机A相
#define ENCODER_RB_PIN (B4)         //右编码机B相

#define GEAR_RATIO (20.0f)          //减速比 
#define LINE_COUNT (13)             //编码器线数
#define ENCODER_PSC (4)             //编码器分频系数
#define CYCLES_CM (PI * 4.8f)       //一圈的周长

#define PIT_CHANNEL (PIT_TIM_A0)    //编码器速度定时器
#define PIT_PERIOD_MS (10)          //编码器速度定时器定时周期

#define OLED_UPDATE_TIME (10)       //OLED刷新时间

typedef struct {
    volatile int32 encoder_count;   
    volatile int32 last_count;
    volatile float speed;
    gpio_pin_enum pin_a;
    gpio_pin_enum pin_b;
    uint8 last_state;
    float dist; //距离
} Encoder;

void encoder_isr(uint32 event, void* ptr);
void pit_iqr_callback(uint32 event, void* ptr);
void encoder_init(void);

float get_left_speed(void);
float get_right_speed(void);
float dif_speed(void);
uint8 get_now_time(void);
int32 get_lef_encoder_count(void);
int32 get_rig_encoder_count(void);

float get_avg_dist(void);
void  distance_reset(void);

#endif