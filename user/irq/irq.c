/**
 * @file irq.c
 * @brief 中断服务函数（IRQ Handler）与中断优先级配置
 *
 * 本文件只做三件事：
 *   1. irq_init()         统一设置中断优先级（在开中断之前调用）
 *   2. TIMA0_IRQHandler   10 ms 控制节拍（PIT，TIM_A0）
 *   3. GROUP1_IRQHandler  编码器 EXTI（GPIOA / GPIOB 共用这一条中断线）
 *   4. UART1_IRQHandler   HWT101 陀螺仪接收
 *
 * 注意：
 *   - UART2_IRQHandler 已经写在 blueserial.c 里，这里不要再定义，否则链接冲突。
 *   - 这些函数名必须和 startup_mspm0g350x_gcc.c 里的向量表完全一致，
 *     并且不能加 static，否则链接器找不到，等于没写。
 */

#include "zf_common_headfile.h"

#include "irq.h"

//-------------------------------------------------------------------------------------------------------------------
// 函数简介     中断优先级配置
// 参数说明     void
// 返回参数     void
// 使用示例     irq_init();
// 备注信息     必须在使能对应中断（pit_ms_init / exti_init / uart_init）之前调用
//-------------------------------------------------------------------------------------------------------------------
void irq_init(void)
{
    // GROUP1 用最高优先级：编码器边沿不能被 10 ms 控制中断拖住，
    // 否则控制中断执行期间产生的边沿只能排队，读引脚状态时就会漏计数。
    // 注意 GPIOA_INT_IRQn 和 GPIOB_INT_IRQn 在芯片头文件里是同一个值（1）。
    interrupt_set_priority(GPIOA_INT_IRQn, IRQ_PRIO_ENCODER);

    // TIMA0 故意和 UART1(2)、UART2(2) 设成同一优先级：
    // 同优先级的中断不能互相打断，所以 PIT 里的 hwt101_poll() 不可能插到
    // UART1 中断的 fifo_write_buffer() 中间，省掉一把锁。
    interrupt_set_priority(TIMA0_INT_IRQn, IRQ_PRIO_CONTROL);
}

//-------------------------------------------------------------------------------------------------------------------
// 中断服务函数 TIMA0，对应 pit_ms_init(PIT_TIM_A0, ...) 的 10 ms 节拍
// 备注信息     回调函数本身在 encoder.c 的 pit_iqr_callback() 里
//-------------------------------------------------------------------------------------------------------------------
void TIMA0_IRQHandler(void)
{
    // MSPM0 的 CPU_INT 标志只有写 ICLR（或读 IIDX）才会清，
    // 不清的话退出中断后立刻又会进来，表现和死机一样。
    // 这里把 LOAD / ZERO 两种事件位一起清掉，清一个没置位的位没有副作用。
    DL_TimerA_clearInterruptStatus(TIMA0, DL_TIMERA_INTERRUPT_LOAD_EVENT | DL_TIMERA_INTERRUPT_ZERO_EVENT);

    // zf 的 pit_callback_list 默认是 NULL，未注册回调时不能直接调用。
    if (pit_callback_list[PIT_TIM_A0] != NULL)
    {
        pit_callback_list[PIT_TIM_A0](0, pit_callback_ptr_list[PIT_TIM_A0]);
    }
}

//-------------------------------------------------------------------------------------------------------------------
// 中断服务函数 GROUP1，GPIOA / GPIOB 的外部中断共用
// 备注信息     编码器 A/B 相（B1、B4、B8、B9）都挂在 GPIOB 上
//-------------------------------------------------------------------------------------------------------------------
void GROUP1_IRQHandler(void)
{
    uint32 iidx;
    uint32 index;

    // CPU_INT.IIDX 的值 = 引脚号 + 1（0 表示没有挂起的中断）；
    // 读这个寄存器时硬件会自动清掉对应那一位的 RIS 标志，所以不需要手动写 ICLR。
    // 一次读只清一个（最高优先级的那个），剩下的挂起位会在退出后再次触发本函数。
    iidx = gpio_group[0]->CPU_INT.IIDX; // GPIOA
    if (iidx != 0U)
    {
        index = iidx - 1U;
        // 第二个参数 event 由 zf 的 exti 回调约定为触发方式，encoder_isr 用不到，传 0 即可
        exti_callback_list[index](0, exti_callback_ptr_list[index]);
    }

    iidx = gpio_group[1]->CPU_INT.IIDX; // GPIOB
    if (iidx != 0U)
    {
        index = iidx - 1U;
        exti_callback_list[index](0, exti_callback_ptr_list[index]);
    }
}

//-------------------------------------------------------------------------------------------------------------------
// 中断服务函数 UART1，对应 hwt101_init() 里打开的接收中断
// 备注信息     回调函数在 hwt101.c 的 hwt101_rx_callback() 里，内部会把 RX FIFO 读空
//-------------------------------------------------------------------------------------------------------------------
void UART1_IRQHandler(void)
{
    // 读 IIDX 判断中断源，这个读动作本身就会清掉最高优先级的挂起位
    switch (DL_UART_Main_getPendingInterrupt(UART1))
    {
    case DL_UART_IIDX_RX:
    {
        uart_callback_list[UART_1](UART_INTERRUPT_STATE_RX, uart_callback_ptr_list[UART_1]);
    }
    break;
    case DL_UART_IIDX_TX:
    {
        uart_callback_list[UART_1](UART_INTERRUPT_STATE_TX, uart_callback_ptr_list[UART_1]);
    }
    break;
    default:
        break;
    }

    // 把剩余挂起标志（含接收中断 RXINT）一次清干净，防止退出后重复进入
    DL_UART_Main_clearInterruptStatus(UART1, UART1->CPU_INT.RIS);
}
