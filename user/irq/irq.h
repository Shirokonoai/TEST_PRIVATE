/**
 * @file irq.h
 * @brief 中断服务函数（ISR）集中配置
 *
 * 逐飞 zf 库只提供“回调表 + 注册接口”（pit_ms_init / uart_set_callback /
 * exti_init），ISR 本体由用户提供。启动文件 startup_mspm0g350x_gcc.c 里每个
 * 中断都是 weak alias 到 Default_Handler（while(1)），没有同名强符号就会卡死。
 * 这个模块就是把 ISR 本体和中断优先级统一放在一处。
 */

#ifndef __IRQ_H__
#define __IRQ_H__

/*
 * 中断优先级：数值越小优先级越高。
 * MSPM0G3507 的 NVIC 只有 2 位优先级，有效范围 0~3。
 */
#define IRQ_PRIO_ENCODER (0U) // GROUP1：编码器 EXTI，最高优先级，避免控制中断期间丢计数
#define IRQ_PRIO_CONTROL (2U) // TIMA0：10 ms 控制节拍，故意和 UART1/UART2(2) 同级

void irq_init(void);

#endif
