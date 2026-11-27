/**
 * @file blue_serial.h
 * @brief 基于逐飞 UART 的蓝牙串口模块。
 *
 * 保留原 STM32 BlueSerial 的主要功能：
 *   1. 接收 [payload] 格式的数据包；
 *   2. 发送单字节、数组、字符串、定长数字和格式化字符串；
 *   3. 在数据包未处理期间，忽略新的包起始字符 '['。
 */

#ifndef _BLUESERIAL_H_
#define _BLUESERIAL_H_

#include "zf_common_headfile.h"

/* ============================================================================
 *                          蓝牙初始化配置区
 * ============================================================================
 *
 * 修改蓝牙串口时，下面的串口号、寄存器、中断名、TX/RX 引脚必须成组替换。
 * 当前默认使用 MSPM0 UART2：
 *
 *   单片机 TX = PA21  ->  蓝牙模块 RX
 *   单片机 RX = PA22  <-  蓝牙模块 TX
 *
 * 注意串口线要交叉连接，并且蓝牙模块和单片机必须共地。
 * ------------------------------------------------------------------------- */

/* 使用的逐飞 UART 模块编号。可选：UART_0、UART_1、UART_2、UART_3。 */
#define BLUE_SERIAL_UART_INDEX          (UART_2)

/* 与 UART_INDEX 对应的硬件寄存器对象，用于中断入口清除 RX 标志。 */
#define BLUE_SERIAL_UART_REG            (UART2)

/* 与 UART_INDEX 对应 Cortex-M 中断号，用于设置 NVIC 优先级。 */
#define BLUE_SERIAL_UART_IRQN           (UART2_INT_IRQn)

/*
 * 与 UART_INDEX 对应的启动文件中断入口名字。
 * 若改为 UART_3，应同步改为 UART3_IRQHandler。
 */
#define BLUE_SERIAL_UART_IRQ_NAME       UART2_IRQHandler

/* 蓝牙串口发送引脚、接收引脚，必须选择与 UART_INDEX 对应的逐飞枚举。 */
#define BLUE_SERIAL_TX_PIN              (UART2_TX_A21)
#define BLUE_SERIAL_RX_PIN              (UART2_RX_A22)

/*
 * HC-05/HC-06 常用默认值：
 *   9600 baud、8 data bits、no parity、1 stop bit。
 * 逐飞 uart_init() 本身固定配置为 8N1，修改波特率后手机/电脑端必须同步。
 */
#define BLUE_SERIAL_BAUDRATE            (9600U)

/* 蓝牙接收中断优先级。数值越小优先级越高，允许范围通常为 0~7。 */
#define BLUE_SERIAL_IRQ_PRIORITY        (2U)

/* 接收数据包缓冲区大小，包含结尾 '\0'。 */
#define BLUE_SERIAL_RX_PACKET_SIZE      (100U)

/* 格式化字符串内部临时缓冲区大小。 */
#define BLUE_SERIAL_PRINTF_BUFFER_SIZE  (100U)

/*
 * 在线 PID 增益允许的最大绝对值。
 * 用于拒绝 1e30、NaN、Inf 等明显错误输入，防止误发命令让电机失控。
 */
#define BLUE_SERIAL_PID_GAIN_ABS_MAX    (100000.0f)

/*
 * 用户自己的 PID 赋值回调。
 * 蓝牙模块只负责解析 [名称,数值]，具体把数值写到哪个 PID 变量由用户决定。
 */
typedef void (*blue_serial_pid_callback_t)(const char *name, float value);

/* ============================================================================
 *                             配置区结束
 * ========================================================================== */

/*
 * 蓝牙收到的有效数据，例如收到 [slider,Kp,1.2] 后内容为：
 * "slider,Kp,1.2"
 */
extern char BlueSerial_RxPacket[BLUE_SERIAL_RX_PACKET_SIZE];

/*
 * 新数据包就绪标志。
 * 该标志为 1 时不会接收新的 '[' 开头的包。用户处理完 RxPacket 后，
 * 必须调用 BlueSerial_ClearRxFlag() 或在主循环中手动写 0。
 */
extern volatile uint8 BlueSerial_RxFlag;

void BlueSerial_Init(void);

void BlueSerial_SendByte(uint8 byte);
void BlueSerial_SendArray(const uint8 *array, uint32 length);
void BlueSerial_SendString(const char *string);
void BlueSerial_SendNumber(uint32 number, uint8 length);
void BlueSerial_Printf(const char *format, ...);

uint8 BlueSerial_IsRxReady(void);
char *BlueSerial_GetRxPacket(void);
void BlueSerial_ClearRxFlag(void);
void BlueSerial_SetPidCallback(blue_serial_pid_callback_t callback);
void BlueSerial_ProcessCommand(void);

/* 由 BLUE_SERIAL_UART_IRQ_NAME 配置的芯片 UART 中断入口。 */
void BLUE_SERIAL_UART_IRQ_NAME(void);

#endif
