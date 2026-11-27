/**
 * @file oled.h
 * @brief 基于逐飞软件 IIC 的 SSD1306 OLED 接口。
 */

#ifndef _OLED_H_
#define _OLED_H_

#define OLED_SCL_PIN                    (B6)
#define OLED_SDA_PIN                    (B7)
#define OLED_IIC_ADDRESS                (0x3C)  /* 7 位地址，原工程写地址为 0x78 */

#define OLED_CMD  (0U)
#define OLED_DATA (1U)

#include "zf_common_headfile.h"

void OLED_ColorTurn(uint8 enable);
void OLED_DisplayTurn(uint8 enable);
void OLED_WR_Byte(uint8 data, uint8 mode);
void OLED_Set_Pos(uint8 x, uint8 page);
void OLED_Display_On(void);
void OLED_Display_Off(void);
void OLED_Clear(void);
void OLED_ShowChar(uint8 x, uint8 y, uint8 chr, uint8 sizey);
void OLED_ShowNum(uint8 x, uint8 y, uint32 num, uint8 len, uint8 sizey);
void OLED_ShowString(uint8 x, uint8 y, uint8 *chr, uint8 sizey);
void OLED_ShowChinese(uint8 x, uint8 y, uint8 no, uint8 sizey);
void OLED_DrawBMP(uint8 x, uint8 y, uint8 sizex, uint8 sizey, uint8 *bmp);
void OLED_Init(void);
void OLED_ShowFloatStr(uint8 x, uint8 y, float num, uint8 sizey);
void OLED_ShowBin8(uint8 x, uint8 y, uint8 mask, uint8 sizey);

#endif
