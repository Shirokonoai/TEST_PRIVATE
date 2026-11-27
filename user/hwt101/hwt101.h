#ifndef __HWT101_H__
#define __HWT101_H__

#include "zf_common_headfile.h"

#define HWT101_UART_NUM (UART_1)                //串口编号
#define HWT101_UART_BAUDRATE (115200)           //波特率
#define HWT101_TX_PIN   (UART1_TX_A17)          //发送引脚
#define HWT101_RX_PIN   (UART1_RX_A18)          //接收引脚

#define HWT101_IRQ_LEVLE    (0)                 //中断等级

#define FRAME_LEN (11)                          //数据长度
#define HWT101_FIFO_SIZE  (64)                  //接收缓冲区大小
#define HWT101_FIFO_DTYPE (FIFO_DATA_8BIT)      //接收缓冲区数据类型

#define HWT101_OFFSET   (0.0f)                  //偏移量

typedef struct{

    volatile float ax;                          //加速度
    volatile float ay;
    volatile float az;

    volatile float gx;                          //角速度
    volatile float gy;
    volatile float gz;

    volatile float temp;                        //温度

    volatile float yaw;                         //航向角
    volatile float pitch;                       //俯仰角    
    volatile float roll;                        //横滚角

}Hwt101_Ctx;


void hwt101_init(void);
void hwt101_rx_callback(uint32 event, void* ptr);
void hwt101_poll(void);
float get_angle(void);
void reset_angle(void);

#endif