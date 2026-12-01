#include "motion.h"

#include "irq.h"        //中断服务函数与优先级配置

PID speed_l_pid = {
    .kp = 80.0f,
    .ki = 0.0f,
    .kd = 0.0f,
};

PID speed_r_pid = {
    .kp = 80.0f,
    .ki = 0.0f,
    .kd = 0.0f,
};

PID angle_pid = {
    .kp = 1.0f,
    .ki = 0.0005f,
    .kd = 0.0f,
};

PID trace_pid = {
    .kp = 25.0f,
    .ki = 0.003f,
    .kd = 0.0f,
};

static volatile uint8 key_control_launch = 0;   //控制任务启动
static volatile uint8 key_control_change = 0;   //控制任务切换
static volatile uint8 key_hwt_init = 0;         //重置角度

static int8 trace_weight[8] = {-7, -5, -3, -1, 1, 3, 5, 7}; //灰度传感器权重

static uint8 not_full_white_jud_count;          //非全白计数
static uint8 full_white_jud_count;              //全白计数数
static uint8 task_4_count = 0;                  //计数器(记录圈数)

static volatile motion_task_enum cur_motion_task = MOTION_TASK_1;  //当前任务
static volatile task_1_state_enum task_1_state = TASK_1_IDLE;    //任务1状态
static volatile task_2_state_enum task_2_state = TASK_2_IDLE;    //任务2状态
static volatile task_3_state_enum task_3_state = TASK_3_IDLE;    //任务3状态
static volatile task_4_state_enum task_4_state = TASK_4_IDLE;    //任务4状态

static task_3_state_enum task_3_pre_state = TASK_3_IDLE;   //任务3之前状态
static task_4_state_enum task_4_pre_state = TASK_4_IDLE;   //任务4之前状态

static float frozen_steering = 0.0f;  //冻结转向
static float lose_trace_frozen_steering = 0.0f;  //丢失轨迹时冻结转向

/* 初始化控制程序 */
void motion_init(void)
{
    motor_init();
    motor_set_direction(1, 1);

    hwt101_init();

    graysensor_init();

    PID_Init(&angle_pid, MAX_WHEEL_SPEED, MIN_WHEEL_SPEED, SYSTEM_TICK_MS);
    PID_Init(&trace_pid, MAX_WHEEL_SPEED, MIN_WHEEL_SPEED, SYSTEM_TICK_MS);

    PID_Init(&speed_l_pid, SPEED_MAX, SPEED_MIN, SYSTEM_TICK_MS);
    PID_Init(&speed_r_pid, SPEED_MAX, SPEED_MIN, SYSTEM_TICK_MS);

    key_init(SYSTEM_TICK_MS);

    irq_init();             //配置中断优先级 必须在开启中断之前
    encoder_init();         //最后再开 PIT 中断
}

/* 读取按键状态 */
void key_state(void)
{
    key_state_enum state = key_get_state(KEY_1);    //读取按键1状态
    if(state == KEY_SHORT_PRESS)
    {
        key_control_launch = (key_control_launch + 1) % 2;  //重新启动时更新控制任务启动状态

        if(key_control_launch)
        {                             //初始化任务状态
            task_1_state = TASK_1_IDLE;
            task_2_state = TASK_2_IDLE;
            task_3_state = TASK_3_IDLE;
            task_4_state = TASK_4_IDLE;
            task_4_count = 0;

            distance_reset();
        }
        else {task_quit();}
        key_clear_state(KEY_1);                             //清除按键状态
    }
    else if(state == KEY_LONG_PRESS)
    {
        key_control_launch = 0;        //重置计数
        key_clear_state(KEY_1);
    }

    state = key_get_state(KEY_2);              //读取按键2状态
    if(state == KEY_SHORT_PRESS)
    {
        task_quit();                           //每次切换任务状态退出正在执行的任务
        task_1_state = TASK_1_IDLE;            //初始化任务状态
        task_2_state = TASK_2_IDLE;
        task_3_state = TASK_3_IDLE;
        task_4_state = TASK_4_IDLE;
        key_control_change = (key_control_change + 1) % 4;  //更新控制任务切换状态
        key_clear_state(KEY_2);

    }
    else if(state == KEY_LONG_PRESS)
    {
        key_control_change = 0;        //重置计数
        key_clear_state(KEY_2);
    }

    // state = key_get_state(KEY_3);
    // if(state == KEY_SHORT_PRESS)
    // {
    //     key_hwt_init++;
    //     key_clear_state(KEY_3);

    // }
    // else if(state == KEY_LONG_PRESS)
    // {
    //     key_hwt_init = 0;
    //     key_clear_state(KEY_3);
    // } 
}

/* 切换任务启停状态 */
static motion_state_enum motion_task_start(void)
{
    return (key_control_launch == 0) ? MOTION_STOP : MOTION_START;
}

/* 切换任务 */
static motion_task_enum motion_task_change(void)
{
    switch(key_control_change)
    {
        case 0:
            return MOTION_TASK_1;
        case 1:
            return MOTION_TASK_2;
        case 2:
            return MOTION_TASK_3;
        case 3:
            return MOTION_TASK_4;
        default:
            return MOTION_TASK_1;
    }
}

/* 切换oled显示状态 */
// static motion_oled_show_enum motion_oled_change(void)
// {
//     return (key_oled_change == 0) ? MOTION_OLED_SHOW_1 : MOTION_OLED_SHOW_2;
// }

/* 进入任务 */
void motion_task_entry(void)
{
    key_state();            //读取按键状态
    cur_motion_task = motion_task_change();  //获取任务
    switch(cur_motion_task)
    {
        case MOTION_TASK_1:
            motion_task_1();
            break;
        case MOTION_TASK_2:
            motion_task_2();
            break;
        case MOTION_TASK_3:
            motion_task_3();
            break;
        case MOTION_TASK_4:
            motion_task_4();
            break;
        default:
            break;
    }
}

/* 退出任务 */
void task_quit(void)
{
    frozen_steering = 0;
    task_4_count = 0;
    motor_stop();
    PID_Reset(&angle_pid);
    PID_Reset(&trace_pid);
    PID_Reset(&speed_l_pid);
    PID_Reset(&speed_r_pid);
    distance_reset();
    key_control_launch = 0; //锁死退出状态
}

/*
    连续两拍非全白检测 
    检测到白返回0
    检测到黑返回1
*/
static uint8 continue_detect_not_full_write(void)
{
    if(graysensor_get_data() != 0){not_full_white_jud_count++;}                     //非全白计数
    else{not_full_white_jud_count = 0;}                                             //小于两次时为全白则归零
    if(not_full_white_jud_count >= 2) {not_full_white_jud_count = 0; return 1;}     //连续两次非全白则返回1
    else return 0;
}

static uint8 check_lose_gray(void)
{
    if(graysensor_get_data() == 0) {full_white_jud_count++;}                //全白计数
    else {full_white_jud_count = 0;}                                        //小于两次时为非全白则归零
    if(full_white_jud_count >= 2) {full_white_jud_count = 0; return 1;}     //连续两次全白则返回1
    else return 0;
}

static float get_trace_position(uint8 data)
{
    uint8 active_count = 0;
    float position = 0.0f;
    for(int i = 0; i < 8; i++)
    {
        if(((data >> i) & 0x01) == 1)
        {
            active_count++;
            position += trace_weight[7-i];
        }
    }

    if(active_count == 0) {return 0.0f;}            //除零
    return position / (float)active_count / 7.0f;   //归一化

}

/* 速度环pid */
void set_wheel_speed(float speed_l, float speed_r)
{
    speed_l_pid.target = speed_l;
    speed_l_pid.actual = get_lef_encoder_count();

    speed_r_pid.target = speed_r;
    speed_r_pid.actual = get_rig_encoder_count();

    PID_Update(&speed_l_pid);
    PID_Update(&speed_r_pid);

    motor_set((int32)speed_l_pid.out, (int32)speed_r_pid.out);  //speed_pid.out输出command
}

/* 对外环返回数据进行处理 */
static void request_wheel_speed(float base_speed, float steering)
{
    float request_speed_l = base_speed - steering;
    float request_speed_r = base_speed + steering;

    request_speed_l = (request_speed_l >= 5) ? request_speed_l : 5;
    request_speed_l = (request_speed_l <= MAX_WHEEL_SPEED) ? request_speed_l : MAX_WHEEL_SPEED;

    request_speed_r = (request_speed_r >= 5) ? request_speed_r : 5;
    request_speed_r = (request_speed_r <= MAX_WHEEL_SPEED) ? request_speed_r : MAX_WHEEL_SPEED;
    set_wheel_speed(request_speed_l, request_speed_r);
}

/* 航向环pid */
static void control_yaw(float target, float base_speed)
{
    float now_angle = get_angle();      //获取当前角度(°)

    float err = target - now_angle;     //计算误差
    if(err > 180) {err -= 360;}                 //误差大于180°则减去360°
    else if(err < -180) {err += 360;}           //误差小于-180°则加上360°

    angle_pid.target = 0.0f;        //设定目标角度(°)
    angle_pid.actual = -err;        //设定当前角度(°)
    PID_Update(&angle_pid);         //更新航向PID

    request_wheel_speed(base_speed, angle_pid.out);   //angle_pid.out输出cm/s
}

/* 循迹环pid */
static void control_trace(float target, float base_speed)
{
    if(graysensor_get_data() != 0U)
    {
        uint8 data = graysensor_get_data(); //获取灰度传感器数据
        float trace_sum_line = get_trace_position(data);                 //灰度传感器数据求和
        trace_pid.target = target;          //设定目标灰度值
        trace_pid.actual = trace_sum_line;  //设定当前灰度值
        PID_Update(&trace_pid);             //更新循迹PID
        request_wheel_speed(base_speed, trace_pid.out);                 //trace_pid.out输出cm/s
    }
    else
    {
        request_wheel_speed(base_speed, trace_pid.out);                 //可作为出弯保持姿态，亦可作为丢线处理
    }
}

/* 切换状态判断 */
static uint8 task_1_state_detect(void)
{
    float dist = get_avg_dist();
    if(dist >= 100.0f && continue_detect_not_full_write())
    {
        distance_reset();
        return 1;
    }
    return 0;
}

static uint8 task_2_state_detect(task_2_state_enum task_2_state, float dist)
{
    switch(task_2_state)
    {
        case TASK_2_HEADING_0:
            if(dist >= STRIGHT_LENGTH && continue_detect_not_full_write()) 
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_2_TRACE_0:
            if(dist >= ARC_LENGTH && check_lose_gray()) 
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_2_HEADING_1:
            if(dist >= STRIGHT_LENGTH && continue_detect_not_full_write())
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_2_TRACE_1:
            if(dist >= ARC_LENGTH && check_lose_gray())
            {
                distance_reset();
                return 1;
            }
            break;

        default:
            break;
    }
    return 0;
}

static uint8 task_3_state_detect(task_3_state_enum task_3_state, float dist)
{
    switch(task_3_state)
    {
        case TASK_3_IDLE:
        case TASK_3_HEADING_0:
            if(dist >= TURN_LENGTH && continue_detect_not_full_write()) 
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_3_TRACE_0:
        case TASK_3_TRACE_1:
            if(check_lose_gray())
            {
                return 1;
            }
            break;

        case TASK_3_HEADING_1:
            if(dist >= TURN_LENGTH && continue_detect_not_full_write())
            {
                distance_reset();
                return 1;
            }
            break;

        default:
            break;
    }
    return 0;
}

static uint8 task_4_state_detect(task_4_state_enum task_4_state, float dist)
{
    switch(task_4_state)
    {
        case TASK_4_IDLE:
        case TASK_4_HEADING_0:
            if(dist >= 1.2*TURN_LENGTH && continue_detect_not_full_write())
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_4_TRACE_0:
            if(check_lose_gray())
            {
                return 1;
            }
            break;

        case TASK_4_HEADING_1:
            if(dist >= 1.1*TURN_LENGTH && continue_detect_not_full_write())
            {
                distance_reset();
                return 1;
            }
            break;

        case TASK_4_TRACE_1:
            if(check_lose_gray())
            {
                return 1;
            }
            break;

        default:
            break;
    }
    return 0;
}

static uint8 task_2_leave_arc(float dist, float steering)
{
    if(dist >= CAR_LENGTH){return 1;}
    float ratio = 1.0f - 0.5 * dist / CAR_LENGTH;   /* 1 → 0 */
    // if(ratio < 0.4f) {ratio = 0.4f;}
    request_wheel_speed(SPEED_MID, steering * ratio);
    return 0;
}

static uint8 task_3_leave_arc(float dist, float steering)
{
    if(dist >= CAR_LENGTH){return 1;}
    float ratio = 1.0f - 0.5 * dist / CAR_LENGTH;   /* 1 → 0 */
    request_wheel_speed(SPEED_MID, steering * ratio);
    return 0;
}

static uint8 task_4_leave_arc(float dist, float steering)
{
    if(dist >= CAR_LENGTH){return 1;}
    float ratio = 1.0f - 0.5 * dist / CAR_LENGTH;   /* 1 → 0 */
    request_wheel_speed(SPEED_MID, steering * ratio);
    return 0;
}

/* 任务1 */
void motion_task_1(void)
{
    if(motion_task_start() != MOTION_START) //检测是否启动任务
    {
        return;
    }
    
    switch(task_1_state)    //任务状态机
    {   case TASK_1_IDLE:
        {
            reset_angle();
        }   //从待机状态转为航向状态

        case TASK_1_HEADING:
        {   
            task_1_state = TASK_1_HEADING;                      //更新任务状态
            control_yaw(0, SPEED_HIGH);                          //航向控制
            uint8 detect = task_1_state_detect();
            if(detect) {task_1_state = TASK_1_DONE;}            //切换状态
            break;
        }

        case TASK_1_DONE:
        {   
            task_quit();            //退出任务
            break;
        }
    }
}

/* 任务2 */
void motion_task_2(void)
{
    if(motion_task_start() != MOTION_START)
    {
        return;
    }

    float task_2_dist = get_avg_dist();
    uint8 detect = task_2_state_detect(task_2_state, task_2_dist);

    switch(task_2_state)
    {
        case TASK_2_IDLE: 
        {
            frozen_steering = 0;
            reset_angle();
        }

        case TASK_2_HEADING_0:
        {   
            task_2_state = TASK_2_HEADING_0;
            control_yaw(0, SPEED_MID);
            if(detect)
            {
                detect = 0; 
                task_2_state = TASK_2_TRACE_0;
                PID_Reset(&angle_pid);
            }         //切换状态，进入循迹
            break;
        }

        case TASK_2_TRACE_0:
        {
            control_trace(0, SPEED_MID);
            if(detect) 
            {   
                detect = 0;
                frozen_steering = trace_pid.out;
                task_2_state = TASK_2_EXIT_HOLD;
                PID_Reset(&trace_pid);
            }      //全白切换状态进入航向
            break;
        }

        case TASK_2_EXIT_HOLD:
        {
            if(task_2_leave_arc(task_2_dist, frozen_steering)) 
            {
                distance_reset();
                task_2_state = TASK_2_HEADING_1;
                frozen_steering = 0;
            }
            break;
        }

        case TASK_2_HEADING_1:
        {
            control_yaw(-180.0f, SPEED_MID);
            if(detect) 
            {
                detect = 0;
                task_2_state = TASK_2_TRACE_1;
            }
            break;
        }

        case TASK_2_TRACE_1:
        {
            control_trace(0, SPEED_MID);
            if(detect) {detect = 0; task_2_state = TASK_2_DONE;}
            break;
        }

        case TASK_2_LOSE_TRACE:
        {

        }
        case TASK_2_DONE:
        {   
            task_quit();
            break;
        }
    }
}

/* 任务3 */
void motion_task_3(void)
{
    if(motion_task_start() != MOTION_START)
    {
        return;
    }
    
    float task_3_dist = get_avg_dist();
    uint8 detect = task_3_state_detect(task_3_state, task_3_dist);

    switch(task_3_state)
    {
        case TASK_3_IDLE:
        {
            task_3_pre_state = TASK_3_IDLE;
            frozen_steering = 0;
            lose_trace_frozen_steering = 0;
            reset_angle();
        }

        case TASK_3_HEADING_0:
        {   
            task_3_state = TASK_3_HEADING_0;

            // if(task_3_dist <= TURN_LENGTH) {control_yaw(0.0f, SPEED_MID);}
            // else {control_yaw(0.0f, SPEED_LOW);}

            control_yaw(0.0f, SPEED_MID);

            if(detect)
            {
                detect = 0;
                task_3_state = TASK_3_TRACE_0;
                PID_Reset(&angle_pid);
            }
            break;
        }

        case TASK_3_TRACE_0:
        {
            // if(task_3_dist <= 0.15 * ARC_LENGTH)
            // {
            //     control_trace(0, SPEED_LOW);
            // }
            // else
            // {
            //     control_trace(0, SPEED_MID);
            // }

            control_trace(0, SPEED_MID);

            if(detect)
            {
                detect = 0;

                if(task_3_dist < ARC_LENGTH)
                {
                    task_3_pre_state = TASK_3_TRACE_0;
                    lose_trace_frozen_steering = trace_pid.out;
                    task_3_state = TASK_3_ERROR;
                    PID_Reset(&trace_pid);
                }
                else
                {
                    distance_reset();
                    frozen_steering = trace_pid.out;
                    task_3_state = TASK_3_EXIT_HOLD;
                    PID_Reset(&trace_pid);
                }
            }
            break;
        }

        case TASK_3_EXIT_HOLD:
        {
            if(task_3_leave_arc(task_3_dist, frozen_steering))
            {
                distance_reset();
                task_3_state = TASK_3_HEADING_1;
                frozen_steering = 0;
            }
            break;
        }

        case TASK_3_HEADING_1:
        {
            // if(task_3_dist <= TURN_LENGTH) {control_yaw(-108.0f, SPEED_MID);}
            // else {control_yaw(-108.0f, SPEED_LOW);}

            control_yaw(-108.0f, SPEED_MID);

            if(detect) {detect = 0; task_3_state = TASK_3_TRACE_1;}
            break;
        }

        case TASK_3_TRACE_1:
        {
            // if(task_3_dist <= 0.15 * ARC_LENGTH){control_trace(0, SPEED_LOW);}
            // else {control_trace(0, SPEED_MID);}
            
            control_trace(0, SPEED_MID);
            
            if(detect)
            {
                detect = 0;

                if(task_3_dist < ARC_LENGTH)
                {
                    task_3_pre_state = TASK_3_TRACE_1;
                    lose_trace_frozen_steering = trace_pid.out;
                    task_3_state = TASK_3_ERROR;
                    PID_Reset(&trace_pid);
                }
                else
                {
                    task_3_state = TASK_3_DONE;
                }
            }
            break;
        }

        case TASK_3_DONE:
        {
            task_quit();
            break;
        }

        case TASK_3_ERROR:
        {
            request_wheel_speed(SPEED_LOW, lose_trace_frozen_steering);
            if(continue_detect_not_full_write()){task_3_state = task_3_pre_state;}
            break;
        }
    }
}

/* 任务4 */
void motion_task_4(void)
{
    if(motion_task_start() != MOTION_START)
    {
        return;
    }

    float task_4_dist = get_avg_dist();
    uint8 detect = task_4_state_detect(task_4_state, task_4_dist);

    switch(task_4_state)
    {
        case TASK_4_IDLE:
        {
            task_4_pre_state = TASK_4_IDLE;
            frozen_steering = 0;
            lose_trace_frozen_steering = 0;
            reset_angle();
        }

        case TASK_4_HEADING_0:
        {
            task_4_state = TASK_4_HEADING_0;
            // if(task_4_dist <= TURN_LENGTH) {control_yaw(0.0f, SPEED_MID);}
            // else {control_yaw(0.0f, SPEED_LOW);}
            control_yaw(0.0f, SPEED_MID);
            if(detect)
            {
                detect = 0; 
                task_4_state = TASK_4_TRACE_0;
                PID_Reset(&angle_pid);
            }
            break;
        }

        case TASK_4_TRACE_0:
        {
            // if(task_4_dist <= 0.15f * ARC_LENGTH) {control_trace(0, SPEED_LOW);}
            // else {control_trace(0, SPEED_MID);}
            control_trace(0, SPEED_HIGH);
            if(detect)
            {
                detect = 0;

                if(task_4_dist < ARC_LENGTH)
                {
                    task_4_pre_state = TASK_4_TRACE_0;
                    lose_trace_frozen_steering = trace_pid.out;
                    task_4_state = TASK_4_ERROR;
                    PID_Reset(&trace_pid);
                }
                else
                {
                    distance_reset();
                    frozen_steering = trace_pid.out;
                    task_4_state = TASK_4_EXIT_HOLD_0;
                    PID_Reset(&trace_pid);
                }
            }
            break;
        }

        case TASK_4_EXIT_HOLD_0:
        {
            if(task_4_leave_arc(task_4_dist, frozen_steering))
            {
                distance_reset();
                task_4_state = TASK_4_HEADING_1;
                frozen_steering = 0;
            }
            break;
        }

        case TASK_4_HEADING_1:
        {
            // if(task_4_dist <= TURN_LENGTH) {control_yaw(-108.0f, SPEED_MID);}
            // else {control_yaw(-108.0f, SPEED_LOW);}
            control_yaw(-108.0f, SPEED_MID);
            if(detect)
            {
                detect = 0; 
                task_4_state = TASK_4_TRACE_1;
                PID_Reset(&angle_pid);
            }
            break;
        }

        case TASK_4_TRACE_1:
        {
            if(task_4_dist <= 0.15f * ARC_LENGTH) {control_trace(0, SPEED_LOW);}
            else {control_trace(0, SPEED_HIGH);}
            if(detect)
            {
                detect = 0;

                if(task_4_dist < ARC_LENGTH)
                {
                    task_4_pre_state = TASK_4_TRACE_1;
                    lose_trace_frozen_steering = trace_pid.out;
                    task_4_state = TASK_4_ERROR;
                    PID_Reset(&trace_pid);
                }
                else
                {
                    distance_reset();
                    frozen_steering = trace_pid.out;
                    task_4_state = TASK_4_EXIT_HOLD_1;
                    PID_Reset(&trace_pid);
                }
            }
            break;
        }

        case TASK_4_EXIT_HOLD_1:
        {
            if(task_4_leave_arc(task_4_dist, frozen_steering))
            {
                distance_reset();
                frozen_steering = 0;
                if(task_4_count == 3) {task_4_state = TASK_4_DONE;}
                else if(task_4_count < 4) {task_4_state = TASK_4_HEADING_0; task_4_count++;}
            }
            break;
        }

        case TASK_4_DONE:
        {
            task_quit();
            break;
        }

        case TASK_4_ERROR:
        {
            request_wheel_speed(SPEED_LOW, lose_trace_frozen_steering);
            if(continue_detect_not_full_write()) {task_4_state = task_4_pre_state;}
            break;
        }
    }
}

/* 外部获取task1状态 */
task_1_state_enum get_task1_state(void)
{
    return task_1_state;
}

/* 外部获取task2状态 */
task_2_state_enum get_task2_state(void)
{
    return task_2_state;
}

/* 外部获取task3状态 */
task_3_state_enum get_task3_state(void)
{
    return task_3_state;
}

/* 外部获取task4状态 */
task_4_state_enum get_task4_state(void)
{
    return task_4_state;
}

/* 外部获取当前任务 */
motion_task_enum get_motion_task(void)
{
    return cur_motion_task;
}
