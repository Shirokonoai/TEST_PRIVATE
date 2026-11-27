#ifndef __MOTION_H__
#define __MOTION_H__

#include "zf_common_headfile.h"

#define SYSTEM_TICK_MS 10       //系统定时器时间间隔

#define MAX_WHEEL_SPEED    100.0f       //最大转向量 counts / 10ms
#define MIN_WHEEL_SPEED    -100.0f      //最小转向值 counts / 10ms

#define SPEED_MAX    2000.0f        //最大速度
#define SPEED_MIN    -2000.0f       //最小速度

#define TRACE_TARGET    0.0f        //轨迹目标值

#define CAR_LENGTH  15.0f                 //车长
#define STRIGHT_LENGTH 100.0f             //直线长
#define ARC_LENGTH (0.9 * PI * 20.0f)     //半圆弧长
#define TURN_LENGTH (0.8 * 128.06248f)    //转向长度

typedef enum{
    MOTION_STOP,
    MOTION_START,
} motion_state_enum;

typedef enum{
    MOTION_TASK_1,
    MOTION_TASK_2,
    MOTION_TASK_3,
    MOTION_TASK_4,
} motion_task_enum;

typedef enum{
    MOTION_OLED_SHOW_1,
    MOTION_OLED_SHOW_2,
} motion_oled_show_enum;

typedef enum{
    SPEED_LOW = 20,
    SPEED_MID = 30,
    SPEED_HIGH = 50,
} speed_level_enum;

typedef enum{
    TASK_1_IDLE,
    TASK_1_HEADING,
    TASK_1_DONE,
    TASK_1_ERROR,
} task_1_state_enum;

typedef enum{
    TASK_2_IDLE,
    TASK_2_HEADING_0,
    TASK_2_TRACE_0,
    TASK_2_EXIT_HOLD,
    TASK_2_HEADING_1,
    TASK_2_TRACE_1,
    TASK_2_DONE,
    TASK_2_LOSE_TRACE,
    TASK_2_ERROR,
} task_2_state_enum;

typedef enum{
    TASK_3_IDLE,
    TASK_3_HEADING_0,
    TASK_3_TRACE_0,
    TASK_3_EXIT_HOLD,
    TASK_3_HEADING_1,
    TASK_3_TRACE_1,
    TASK_3_LOSE_TRACE,
    TASK_3_DONE,
    TASK_3_ERROR,
} task_3_state_enum;

typedef enum{
   TASK_4_IDLE,
   TASK_4_HEADING_0,
   TASK_4_TRACE_0,
   TASK_4_EXIT_HOLD_0,
   TASK_4_HEADING_1,
   TASK_4_TRACE_1,
   TASK_4_EXIT_HOLD_1,
   TASK_4_LOSE_TRACE,
   TASK_4_DONE,
   TASK_4_ERROR,
} task_4_state_enum;

void motion_init(void);
void key_state(void);
static motion_state_enum motion_task_start(void);
static motion_task_enum motion_task_change(void);
static motion_oled_show_enum motion_oled_change(void);
void motion_task_entry(void);
void task_quit(void);
static uint8 continue_detect_not_full_write(void);
static uint8 check_lose_gray(void);

static float get_trace_position(uint8 data);
void set_wheel_speed(float speed_l, float speed_r);
static void request_wheel_speed(float base_speed, float steering);
static void control_yaw(float target, float base_speed);
static void control_trace(float target, float base_speed);
static uint8 task_1_state_detect(void);
static uint8 task_2_state_detect(task_2_state_enum task_2_state, float dist);
static uint8 task_3_state_detect(task_3_state_enum task_3_state, float dist);
static uint8 task_4_state_detect(task_4_state_enum task_4_state, float dist);

static uint8 task_2_leave_arc(float dist, float steering);
static uint8 task_3_leave_arc(float dist, float steering);
static uint8 task_4_leave_arc(float dist, float steering);

void motion_task_1(void);
void motion_task_2(void);
void motion_task_3(void);
void motion_task_4(void);

task_1_state_enum get_task1_state(void);
task_2_state_enum get_task2_state(void);
task_3_state_enum get_task3_state(void);
task_4_state_enum get_task4_state(void);
motion_task_enum get_motion_task(void);

#endif
