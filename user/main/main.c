/**
 * @file main.c
 * @brief MSPM0G3507 空工程入口（模板）
 *
 * 模板只保留最小可编译结构：先执行 SysConfig 生成的时钟/电源/引脚初始化，
 * 然后进入空循环。新建工程时把业务代码写到 user/ 目录下即可，
 * CMake 会递归收集 user/*.c（见 CMakeLists.txt）。
 */


 /* 电机最大空载速度90-100cm/s 
    最大负载速度40-50cm/s
    */
#include "zf_common_headfile.h"

extern PID angle_pid;
extern PID trace_pid;

motion_task_enum last_motion_task = MOTION_TASK_1;

#define OLED_LINE_CHARS (21U)

/*
 * 6x8 字体每行最多 21 个字符。每次把整行写满，较短的新内容在末尾补空格，
 * 可以清除 HEADING 切换为 IDLE 后残留的字符。
 */
static void oled_show_line(uint8 page, const char *text)
{
    char line[OLED_LINE_CHARS + 1U];
    uint8 length = 0;

    while((text[length] != '\0') && (length < OLED_LINE_CHARS))
    {
        line[length] = text[length];
        length++;
    }

    while(length < OLED_LINE_CHARS)
    {
        line[length++] = ' ';
    }

    line[OLED_LINE_CHARS] = '\0';
    OLED_ShowString(0, page, (uint8 *)line, 8);
}

static const char *get_task_state_name(motion_task_enum task)
{
    switch(task)
    {
        case MOTION_TASK_1:
            switch(get_task1_state())
            {
                case TASK_1_IDLE:    return "IDLE";
                case TASK_1_HEADING: return "HEADING";
                case TASK_1_DONE:    return "DONE";
                case TASK_1_ERROR:   return "ERROR";
            }
            break;

        case MOTION_TASK_2:
            switch(get_task2_state())
            {
                case TASK_2_IDLE:      return "IDLE";
                case TASK_2_HEADING_0: return "HEADING0";
                case TASK_2_TRACE_0:   return "TRACE0";
                case TASK_2_EXIT_HOLD: return "HOLD";
                case TASK_2_HEADING_1: return "HEADING1";
                case TASK_2_TRACE_1:   return "TRACE1";
                case TASK_2_DONE:      return "DONE";
                case TASK_2_ERROR:     return "ERROR";
            }
            break;

        case MOTION_TASK_3:
            switch(get_task3_state())
            {
                case TASK_3_IDLE:      return "IDLE";
                case TASK_3_HEADING_0: return "HEADING0";
                case TASK_3_TRACE_0:   return "TRACE0";
                case TASK_3_EXIT_HOLD: return "HOLD";
                case TASK_3_HEADING_1: return "HEADING1";
                case TASK_3_TRACE_1:   return "TRACE1";
                case TASK_3_DONE:      return "DONE";
                case TASK_3_ERROR:     return "ERROR";
            }
            break;

        case MOTION_TASK_4:
            switch(get_task4_state())
            {
                case TASK_4_IDLE:        return "IDLE";
                case TASK_4_HEADING_0:   return "HEADING0";
                case TASK_4_TRACE_0:     return "TRACE0";
                case TASK_4_EXIT_HOLD_0: return "HOLD0";
                case TASK_4_HEADING_1:   return "HEADING1";
                case TASK_4_TRACE_1:     return "TRACE1";
                case TASK_4_EXIT_HOLD_1: return "HOLD1";
                case TASK_4_DONE:        return "DONE";
                case TASK_4_ERROR:       return "ERROR";
            }
            break;
    }

    return "UNKNOWN";
}

static void oled_show_task_page(uint8 task_number)
{
    char line[32];
    uint8 gray_data = graysensor_get_data();
    uint8 i;
    float avg_speed = (get_left_speed() + get_right_speed()) * 0.5f;
    motion_task_enum task = get_motion_task();

    snprintf(line, sizeof(line), "T%u:%s", task_number, get_task_state_name(task));
    oled_show_line(0, line);

    snprintf(line, sizeof(line), "V:%5.1f A:%6.1f", avg_speed, get_angle());
    oled_show_line(1, line);

    line[0] = 'G';
    line[1] = ':';
    for(i = 0; i < 8U; i++)
    {
        line[2U + i] = (gray_data & (0x80U >> i)) ? '1' : '0';
    }
    line[10] = '\0';
    oled_show_line(2, line);

    snprintf(line, sizeof(line), "DIST:%7.2f", get_avg_dist());
    oled_show_line(3, line);

    snprintf(line, sizeof(line), "A Kp%g Ki%g Kd%g",
             angle_pid.kp, angle_pid.ki, angle_pid.kd);
    oled_show_line(4, line);

    snprintf(line, sizeof(line), "T Kp%g Ki%g Kd%g",
             trace_pid.kp, trace_pid.ki, trace_pid.kd);
    oled_show_line(5, line);
}

void oled_show_task_1(void)
{
    oled_show_task_page(1U);
}

void oled_show_task_2(void)
{
    oled_show_task_page(2U);
}

void oled_show_task_3(void)
{
    oled_show_task_page(3U);
}

void oled_show_task_4(void)
{
    oled_show_task_page(4U);
}

void oled_show(void)
{
    motion_task_enum now_motion_task  = get_motion_task();
    if(last_motion_task != now_motion_task)
    {
        OLED_Clear();
        last_motion_task = now_motion_task;
    }
    switch(now_motion_task)
    {
        case MOTION_TASK_1:
            oled_show_task_1();
            break;
        case MOTION_TASK_2:
            oled_show_task_2();
            break;
        case MOTION_TASK_3:
            oled_show_task_3();
            break;
        case MOTION_TASK_4:
            oled_show_task_4();
            break;
        default:
            break;
    }
}

/**
 * 主函数
 * 系统初始化并进入主循环
 */
int main(void)
{
    clock_init(80);                       /* 80 MHz 时钟、HFXT、外设电源初始化 */
    motion_init();                        /* 控制程序初始化 */

    OLED_Init();                          /* OLED 初始化 */
    BlueSerial_Init();                    /* 蓝牙串口初始化 */

    static uint32 last_time = 0;
    while (1)
    {
        /* 用户代码 */
        if(get_now_time() - last_time >= OLED_UPDATE_TIME) {oled_show(); last_time = get_now_time();}
    }
}
