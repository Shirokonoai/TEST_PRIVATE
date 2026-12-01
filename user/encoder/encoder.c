#include "encoder.h"

static uint32 now_time = 0;

static float per_cricle_count = GEAR_RATIO * LINE_COUNT * ENCODER_PSC; //一圈的脉冲数
static float samp_s = 1000.0f / (float)PIT_PERIOD_MS; //1s采样次数

/* 正交解码表，0~3行为last_state，0~3列为cur，A相超前（若B相超前，1,-1互换即可） */
static const int8 quad_table[16]={
      0, 1,  -1,  0,
      -1,  0,  0, 1,
     1,  0,  0,  -1,
      0,  -1, 1,  0
};

static Encoder lef_enc = {
    .encoder_count = 0,
    .last_count = 0,
    .speed = 0,
    .pin_a = ENCODER_LA_PIN,
    .pin_b = ENCODER_LB_PIN,
    .last_state = 0,
    .dist = 0,
};

static Encoder rig_enc = {
    .encoder_count = 0,
    .last_count = 0,
    .speed = 0,
    .pin_a = ENCODER_RA_PIN,
    .pin_b = ENCODER_RB_PIN,
    .last_state = 0,
    .dist = 0,
};

/* 回调函数 */
void encoder_isr(uint32 event, void* ptr)
{
    Encoder* enc = (Encoder*)ptr;
    uint8 cur = gpio_get_level(enc->pin_a) << 1 | gpio_get_level(enc->pin_b); //获取当前状态，AB相
    uint8 idx = enc->last_state << 2 | cur; //获取状态索引                                        
    enc->encoder_count += quad_table[idx];
    enc->last_state = cur; //更新状态
}

/* 定时中断回调函数 */
void pit_iqr_callback(uint32 event, void* ptr)
{
    now_time++;
    uint32 pri = interrupt_global_disable(); //关闭中断
    int32 lef_now = lef_enc.encoder_count;
    int32 rig_now = rig_enc.encoder_count;
    lef_enc.encoder_count = 0;
    rig_enc.encoder_count = 0;
    interrupt_global_enable(pri); //开启中断

    lef_enc.last_count = lef_now;
    rig_enc.last_count = rig_now;

    lef_enc.dist += (float)lef_now / per_cricle_count * CYCLES_CM;           //左轮距离(cm)
    rig_enc.dist += (float)rig_now / per_cricle_count * CYCLES_CM;           //右轮距离(cm)

    lef_enc.speed = (float)lef_now / per_cricle_count * samp_s * CYCLES_CM; //左轮速度(cm/s)
    rig_enc.speed = (float)rig_now / per_cricle_count * samp_s * CYCLES_CM; //右轮速度(cm/s)

    hwt101_poll();          //调用陀螺仪读取函数
    graysensor_read();      //调用灰度传感器读取函数
    key_scanner();          //调用按键扫描函数
    motion_task_entry();    //调用运动任务函数

    // motion_control();    //调用运动控制函数
}

/* 初始化编码器 */
void encoder_init(void)
{  
    lef_enc.last_state = gpio_get_level(lef_enc.pin_a) << 1 | gpio_get_level(lef_enc.pin_b);
    rig_enc.last_state = gpio_get_level(rig_enc.pin_a) << 1 | gpio_get_level(rig_enc.pin_b);

    exti_init(ENCODER_LA_PIN, EXTI_TRIGGER_BOTH, encoder_isr, &lef_enc);
    exti_init(ENCODER_RA_PIN, EXTI_TRIGGER_BOTH, encoder_isr, &rig_enc);

    exti_init(ENCODER_LB_PIN, EXTI_TRIGGER_BOTH, encoder_isr, &lef_enc);
    exti_init(ENCODER_RB_PIN, EXTI_TRIGGER_BOTH, encoder_isr, &rig_enc);

    pit_ms_init(PIT_CHANNEL, PIT_PERIOD_MS, pit_iqr_callback, NULL);
}

float get_left_speed(void)
{
    return lef_enc.speed;
}

float get_right_speed(void)
{
    return rig_enc.speed;
}

float dif_speed(void)
{
    return lef_enc.speed - rig_enc.speed;
}

uint8 get_now_time(void)
{
    return now_time;
}

int32 get_lef_encoder_count(void)
{
    return lef_enc.last_count;
}

int32 get_rig_encoder_count(void)
{
    return rig_enc.last_count;
}

float get_avg_dist(void)
{
    return (lef_enc.dist + rig_enc.dist) / 2;
}

void distance_reset(void)
{
    lef_enc.dist = 0;
    rig_enc.dist = 0;
}
