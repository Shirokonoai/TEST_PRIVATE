#include "hwt101.h"

static Hwt101_Ctx hwt101_data;                               //陀螺仪数据结构体

static fifo_struct uart_data_fifo;                           //fifo对象

static uint8 uart_get_data[HWT101_FIFO_SIZE];                //串口数据缓冲区,实际为FIFO存储数据

static float hwt101_offset = 0.0f;                            //陀螺仪偏移量

//串口接收回调函数
void hwt101_rx_callback(uint32 event, void* ptr) 
{   
    (void)event;
    (void)ptr;

    uint8 byte;
    while(uart_query_byte(HWT101_UART_NUM, &byte))                                      //当串口有数据时，将数据存入fifo(读空FIFO)
    {
        fifo_write_buffer(&uart_data_fifo, &byte, 1);                                   
    }
}

//初始化陀螺仪函数
void hwt101_init(void)
{
    fifo_init(&uart_data_fifo, HWT101_FIFO_DTYPE, uart_get_data, HWT101_FIFO_SIZE);     //初始化FIFO缓冲区
    uart_init(HWT101_UART_NUM, HWT101_UART_BAUDRATE, HWT101_TX_PIN, HWT101_RX_PIN);     //初始化串口
    uart_set_callback(HWT101_UART_NUM, hwt101_rx_callback, NULL);                       //设置回调函数
    interrupt_set_priority(UART1_INT_IRQn, HWT101_IRQ_LEVLE);                           //设置中断优先级
    uart_set_interrupt_config(HWT101_UART_NUM, UART_INTERRUPT_CONFIG_RX_ENABLE);        //使能接收中断
}

//获取陀螺仪数据函数
void hwt101_poll(void)
{
    static uint8 frame[FRAME_LEN];                                                       //定义一个数组用于存放接收到的数据
    static uint8 idx = 0;

    uint32 len;
    uint8 byte;
    
    while(fifo_used(&uart_data_fifo) > 0)                                                //当FIFO缓冲区有数据时，将数据存入另一个缓冲区
    {
        len = 1;

        uint32 pri = interrupt_global_disable();
        fifo_state_enum ret = fifo_read_buffer(&uart_data_fifo, &byte, &len, FIFO_READ_AND_CLEAN);
        interrupt_global_enable(pri);
        if(ret != FIFO_SUCCESS)         //将数据从FIFO缓冲区中取出并清楚缓冲区
            break;

        if(idx == 0 && byte != 0x55)                                                     //如果第0位不是0x55(HWT101协议帧头)，则跳过该帧
            continue;
        if(idx == 1 && byte != 0x53)                                                     //如果第1位不是0x53(数据类型,角度帧头)，则跳过该帧
        {
            idx = (byte == 0x55) ? 1 : 0;
            if(idx == 1) { frame[0] = 0x55; }
            continue;
        }

        frame[idx++] = byte;

        if(idx >= FRAME_LEN)
        {
            uint8 sum = 0;
            for(uint8 i = 0; i < FRAME_LEN - 1; i++) sum += frame[i];                     //计算校验和

            if(sum == frame[FRAME_LEN - 1])
            {
                uint16 raw = (uint16)((uint16)frame[7] << 8) | frame[6];                  //将数据帧中的高8位和低8位组合成16位数据
                float angle = (float)raw / 32768.0f * 180.0f;                             //将16位数据转换为角度

                angle -= hwt101_offset;                                                   //减去偏移量
                if(angle > 180.0f) {angle -= 360.0f;}                                     //将角度映射到-180~180之间
                else if(angle < -180.0f) {angle += 360.0f;}

                hwt101_data.yaw = angle;                                                  //将角度存入陀螺仪数据结构体中
            }
            idx = 0;
        }
    }
}

float get_angle(void)
{
    return hwt101_data.yaw;
}

void reset_angle(void)
{
    hwt101_offset += hwt101_data.yaw;
    hwt101_data.yaw = 0.0f;
}
