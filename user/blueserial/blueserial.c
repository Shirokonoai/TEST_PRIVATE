/**
 * @file blue_serial.c
 * @brief 使用逐飞 UART 驱动实现蓝牙收发和 [payload] 协议解析。
 *
 * 本文件不使用 STM32 HAL，也不直接调用 TI DriverLib 函数。发送和接收
 * 都通过逐飞 UART API 完成；UART2_IRQHandler 只负责取出 FIFO 数据、
 * 调用逐飞 UART 回调并清除接收中断标志。
 */

#include "blueserial.h"

#include <stdarg.h>
#include <stdio.h>

char BlueSerial_RxPacket[BLUE_SERIAL_RX_PACKET_SIZE];
volatile uint8 BlueSerial_RxFlag = 0;

/* 数据包解析状态。 */
static uint8 blue_rx_state = 0;
static uint8 blue_rx_index = 0;
static blue_serial_pid_callback_t blue_pid_callback = NULL;

/**
 * @brief 去掉命令名前后的空格，兼容 VOFA 手工输入时多打的空格。
 */
static void blue_serial_trim(char *text)
{
    char *start = text;
    char *end;

    while ((*start == ' ') || (*start == '\t'))
    {
        start++;
    }

    if (start != text)
    {
        memmove(text, start, strlen(start) + 1U);
    }

    end = text + strlen(text);
    while ((end > text) &&
           ((end[-1] == ' ') || (end[-1] == '\t')))
    {
        end--;
    }
    *end = '\0';
}

/**
 * @brief 轻量十进制浮点解析，避免引入体积较大的 scanf/strtod。
 *
 * 支持：123、-12.5、+.75、1.
 * 不支持科学计数法；VOFA+ 滑块和普通文本框通常发送普通十进制数。
 */
static uint8 blue_serial_parse_float(const char *text, float *result)
{
    const char *cursor = text;
    float value = 0.0f;
    float scale = 0.1f;
    float sign = 1.0f;
    uint8 has_digit = 0;

    if ((NULL == text) || (NULL == result))
    {
        return ZF_FALSE;
    }

    while ((*cursor == ' ') || (*cursor == '\t'))
    {
        cursor++;
    }

    if ((*cursor == '+') || (*cursor == '-'))
    {
        if (*cursor == '-')
        {
            sign = -1.0f;
        }
        cursor++;
    }

    while ((*cursor >= '0') && (*cursor <= '9'))
    {
        value = value * 10.0f + (float)(*cursor - '0');
        has_digit = 1;
        cursor++;

        if ((value > BLUE_SERIAL_PID_GAIN_ABS_MAX) ||
            (value < -BLUE_SERIAL_PID_GAIN_ABS_MAX))
        {
            return ZF_FALSE;
        }
    }

    if (*cursor == '.')
    {
        cursor++;
        while ((*cursor >= '0') && (*cursor <= '9'))
        {
            value += (float)(*cursor - '0') * scale;
            scale *= 0.1f;
            has_digit = 1;
            cursor++;

            if ((value > BLUE_SERIAL_PID_GAIN_ABS_MAX) ||
                (value < -BLUE_SERIAL_PID_GAIN_ABS_MAX))
            {
                return ZF_FALSE;
            }
        }
    }

    while ((*cursor == ' ') || (*cursor == '\t'))
    {
        cursor++;
    }

    if ((has_digit == 0U) || (*cursor != '\0'))
    {
        return ZF_FALSE;
    }

    value *= sign;
    if ((value > BLUE_SERIAL_PID_GAIN_ABS_MAX) ||
        (value < -BLUE_SERIAL_PID_GAIN_ABS_MAX))
    {
        return ZF_FALSE;
    }

    *result = value;
    return ZF_TRUE;
}

/**
 * @brief 发送定长十进制数字内部使用的 10 的幂函数。
 */
static uint32 blue_serial_pow10(uint8 exponent)
{
    uint32 result = 1;

    while (exponent--)
    {
        result *= 10U;
    }
    return result;
}

/**
 * @brief 接收状态机。
 *
 * 协议与原 BlueSerial.c 一致：
 *   '[' 开始接收；
 *   ']' 结束当前包并置 BlueSerial_RxFlag=1；
 *   超过缓冲区的数据被忽略；
 *   当上一包尚未处理（Flag=1）时，新 '[' 会被忽略。
 */
static void blue_serial_parse_byte(uint8 data)
{
    if (blue_rx_state == 0U)
    {
        if ((data == (uint8)'[') && (BlueSerial_RxFlag == 0U))
        {
            blue_rx_state = 1U;
            blue_rx_index = 0U;
        }
    }
    else
    {
        if (data == (uint8)']')
        {
            BlueSerial_RxPacket[blue_rx_index] = '\0';
            blue_rx_state = 0U;
            BlueSerial_RxFlag = 1U;
        }
        else if (blue_rx_index < (BLUE_SERIAL_RX_PACKET_SIZE - 1U))
        {
            BlueSerial_RxPacket[blue_rx_index++] = (char)data;
        }
    }
}

/**
 * @brief 逐飞 UART 接收回调。
 *
 * 中断胶水把收到的单字节放在 event 参数中，ptr 当前不使用。
 */
static void blue_serial_uart_callback(uint32 event, void *ptr)
{
    (void)ptr;
    blue_serial_parse_byte((uint8)event);
}

/*
 * ============================================================================
 *                         蓝牙串口初始化
 * ============================================================================
 *
 * 所有可修改项都在 blue_serial.h 顶部的“蓝牙初始化配置区”。
 * 这里依次完成：
 *   1. 用逐飞 uart_init() 配置 UART 和 TX/RX 引脚；
 *   2. 登记逐飞 UART 接收回调；
 *   3. 设置中断优先级；
 *   4. 开启逐飞 UART RX 中断。
 * ========================================================================== */
void BlueSerial_Init(void)
{
    /* 清空上一次运行留下的协议状态和就绪标志。 */
    blue_rx_state = 0U;
    blue_rx_index = 0U;
    BlueSerial_RxPacket[0] = '\0';
    BlueSerial_RxFlag = 0U;

    /*
     * 初始化逐飞 UART。串口号、TX/RX 引脚和波特率来自 blue_serial.h。
     * 如果蓝牙不回复，优先检查：
     *   - 手机/电脑端波特率是否也是 BLUE_SERIAL_BAUDRATE；
     *   - TX/RX 是否交叉连接；
     *   - 蓝牙模块与单片机是否共地；
     *   - 所选 UART 引脚是否与其他外设冲突。
     */
    uart_init(BLUE_SERIAL_UART_INDEX,
              BLUE_SERIAL_BAUDRATE,
              BLUE_SERIAL_TX_PIN,
              BLUE_SERIAL_RX_PIN);

    /* 先将解析回调登记到逐飞 UART 回调表，再打开中断。 */
    uart_set_callback(BLUE_SERIAL_UART_INDEX, blue_serial_uart_callback, NULL);
    interrupt_set_priority(BLUE_SERIAL_UART_IRQN, BLUE_SERIAL_IRQ_PRIORITY);

    /* 清掉初始化前可能残留的 NVIC 挂起状态。 */
    NVIC_ClearPendingIRQ(BLUE_SERIAL_UART_IRQN);

    /* 只需要接收中断；发送采用阻塞方式，不开启 TX 中断。 */
    uart_set_interrupt_config(BLUE_SERIAL_UART_INDEX,
                              UART_INTERRUPT_CONFIG_RX_ENABLE);
}

/**
 * @brief 蓝牙 UART 接收中断入口。
 *
 * 函数名由 BLUE_SERIAL_UART_IRQ_NAME 宏决定。当前展开为 UART2_IRQHandler，
 * 正好覆盖启动文件中的 UART2 弱符号。若把蓝牙改到 UART3，配置区里的
 * IRQ_NAME 必须同步改成 UART3_IRQHandler。
 */
void BLUE_SERIAL_UART_IRQ_NAME(void)
{
    uint8 data;

    /* 一次中断中排空 RX FIFO，并逐字节送入逐飞回调表。 */
    while (uart_query_byte(BLUE_SERIAL_UART_INDEX, &data))
    {
        if (NULL != uart_callback_list[BLUE_SERIAL_UART_INDEX])
        {
            uart_callback_list[BLUE_SERIAL_UART_INDEX](
                (uint32)data,
                uart_callback_ptr_list[BLUE_SERIAL_UART_INDEX]);
        }
    }

    /* 当前只启用 RX 中断，清除 RXINT 防止 FIFO 读空后重复进入。 */
    BLUE_SERIAL_UART_REG->CPU_INT.ICLR = UART_CPU_INT_ICLR_RXINT_CLR;
}

void BlueSerial_SendByte(uint8 byte)
{
    uart_write_byte(BLUE_SERIAL_UART_INDEX, byte);
}

void BlueSerial_SendArray(const uint8 *array, uint32 length)
{
    if ((NULL == array) || (0U == length))
    {
        return;
    }
    uart_write_buffer(BLUE_SERIAL_UART_INDEX, array, length);
}

void BlueSerial_SendString(const char *string)
{
    if (NULL == string)
    {
        return;
    }
    uart_write_string(BLUE_SERIAL_UART_INDEX, string);
}

/**
 * @brief 发送固定长度十进制数字，保留前导 0。
 *
 * 例如 BlueSerial_SendNumber(25, 3) 发送 "025"。
 * 长度大于 10 时会限制为 10；长度超出的前导位会发送 0。
 */
void BlueSerial_SendNumber(uint32 number, uint8 length)
{
    uint8 i;

    if (length > 10U)
    {
        length = 10U;
    }

    for (i = 0; i < length; i++)
    {
        uint8 digit = (uint8)((number /
                              blue_serial_pow10((uint8)(length - i - 1U))) % 10U);
        BlueSerial_SendByte((uint8)('0' + digit));
    }
}

/**
 * @brief 通过蓝牙发送 printf 风格字符串。
 *
 * 最大格式化结果长度为 BLUE_SERIAL_PRINTF_BUFFER_SIZE-1。
 */
void BlueSerial_Printf(const char *format, ...)
{
    char output[BLUE_SERIAL_PRINTF_BUFFER_SIZE];
    va_list args;

    if (NULL == format)
    {
        return;
    }

    va_start(args, format);
    (void)vsnprintf(output, sizeof(output), format, args);
    va_end(args);

    BlueSerial_SendString(output);
}

/**
 * @brief 查询是否收到完整数据包。
 */
uint8 BlueSerial_IsRxReady(void)
{
    return (BlueSerial_RxFlag != 0U) ? ZF_TRUE : ZF_FALSE;
}

/**
 * @brief 获取接收缓冲区指针。
 *
 * 该 API 不清除标志。只要 BlueSerial_RxFlag 为 1，中断不会写入新包，
 * 因此读取期间缓冲区内容保持稳定。
 */
char *BlueSerial_GetRxPacket(void)
{
    return BlueSerial_RxPacket;
}

/**
 * @brief 处理完当前数据包后清除就绪标志。
 */
void BlueSerial_ClearRxFlag(void)
{
    BlueSerial_RxFlag = 0U;
}

/**
 * @brief 注册用户自己的 PID 参数处理函数。
 *
 * 本模块不直接包含或修改 PID 文件。用户后续只需在自己的代码中定义：
 *
 *   void my_pid_callback(const char *name, float value)
 *   {
 *       if (strcmp(name, "Kp") == 0) { ... }
 *   }
 *
 * 然后调用：
 *
 *   BlueSerial_SetPidCallback(my_pid_callback);
 */
void BlueSerial_SetPidCallback(blue_serial_pid_callback_t callback)
{
    blue_pid_callback = callback;
}

/**
 * @brief 解析蓝牙 [名称,数值] 命令并调用用户 PID 回调。
 *
 * VOFA+ 使用普通文本/终端发送，完整帧格式为：
 *
 *   [命令名,数值]
 *
 * 注意 BlueSerial 解析器会去掉最外层 '[' 和 ']'，因此本函数收到的
 * BlueSerial_RxPacket 内容是 "Kp,1.20"，而不是带括号的字符串。
 *
 * 具体名称与 PID 变量的映射由用户注册的 blue_serial_pid_callback_t
 * 完成，本模块不会直接修改任何其他文件中的参数。
 */
void BlueSerial_ProcessCommand(void)
{
    char name[24];
    char *comma;
    uint32 name_length;
    float value;

    if (BlueSerial_RxFlag == 0U)
    {
        return;
    }

    /*
     * 只接受“名称,数字”两个字段。第一个逗号之后直接解析数字，
     * 多余的逗号、字母或其他内容都会导致整条命令被拒绝。
     */
    comma = strchr(BlueSerial_RxPacket, ',');
    if (NULL == comma)
    {
        BlueSerial_RxFlag = 0U;
        return;
    }

    name_length = (uint32)(comma - BlueSerial_RxPacket);
    if ((name_length == 0U) || (name_length >= sizeof(name)))
    {
        BlueSerial_RxFlag = 0U;
        return;
    }

    memcpy(name, BlueSerial_RxPacket, name_length);
    name[name_length] = '\0';
    blue_serial_trim(name);

    if (name[0] == '\0')
    {
        BlueSerial_RxFlag = 0U;
        return;
    }

    if (!blue_serial_parse_float(comma + 1, &value))
    {
        BlueSerial_RxFlag = 0U;
        return;
    }

    if (NULL != blue_pid_callback)
    {
        blue_pid_callback(name, value);
    }

    /*
     * 无论命令是否被识别都释放接收标志。
     * 这样错误命令不会永久阻塞后续正常调参数据。
     */
    BlueSerial_RxFlag = 0U;
}
