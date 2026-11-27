/**
 * @file oled.c
 * @brief 用逐飞软件 IIC 和逐飞公共字体重写原 SSD1306 OLED 模块。
 *
 * 原板 OLED 是两线 I2C，而逐飞 zf_device_oled 默认面向 SPI 版屏幕，
 * 因此这里选择逐飞 zf_driver_soft_iic，而不是改接成 SPI。
 * 显示坐标、6x8/8x16 字体、初始化和页面布局均与原工程一致。
 */

#include "oled.h"
#include "zf_common_font.h"
#include "zf_driver_soft_iic.h"

/*
 * SCL/SDA 时序延时常数。80 MHz 下该值配合 GPIO 操作约得到数百 kHz
 * 的软件 I2C，兼容 SSD1306 的 400 kHz 上限。
 */
#define OLED_SOFT_IIC_DELAY (50U)
#define OLED_WIDTH          (128U)

static soft_iic_info_struct oled_iic;

/**
 * @brief 发送一个控制字节和一包数据。
 *
 * SSD1306 后续数据模式需要先发送 0x40，命令模式先发送 0x00。
 * 使用逐飞 splicing array 可在同一个 START/STOP 事务中发送控制字和负载。
 */
static void oled_write_payload(uint8 control, const uint8 *data, uint32 len)
{
    soft_iic_write_splicing_array(&oled_iic, &control, 1, data, len);
}

void OLED_ColorTurn(uint8 enable)
{
    OLED_WR_Byte(enable ? 0xA7 : 0xA6, OLED_CMD);
}

void OLED_DisplayTurn(uint8 enable)
{
    if (enable == 0U)
    {
        OLED_WR_Byte(0xC8, OLED_CMD);
        OLED_WR_Byte(0xA1, OLED_CMD);
    }
    else
    {
        OLED_WR_Byte(0xC0, OLED_CMD);
        OLED_WR_Byte(0xA0, OLED_CMD);
    }
}

void OLED_WR_Byte(uint8 data, uint8 mode)
{
    uint8 control = mode ? 0x40U : 0x00U;
    oled_write_payload(control, &data, 1);
}

void OLED_Set_Pos(uint8 x, uint8 page)
{
    OLED_WR_Byte((uint8)(0xB0U + page), OLED_CMD);
    OLED_WR_Byte((uint8)(((x & 0xF0U) >> 4) | 0x10U), OLED_CMD);
    OLED_WR_Byte((uint8)(x & 0x0FU), OLED_CMD);
}

void OLED_Display_On(void)
{
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x14, OLED_CMD);
    OLED_WR_Byte(0xAF, OLED_CMD);
}

void OLED_Display_Off(void)
{
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x10, OLED_CMD);
    OLED_WR_Byte(0xAE, OLED_CMD);
}

/**
 * @brief 清空 8 页显存。
 *
 * 每页只建立一个 I2C 事务，避免原实现每个像素都 START/STOP 导致主循环
 * 长时间被阻塞。清屏结果与原逻辑相同。
 */
void OLED_Clear(void)
{
    static const uint8 zero_page[OLED_WIDTH] = {0};
    uint8 page;

    for (page = 0; page < 8; page++)
    {
        OLED_Set_Pos(0, page);
        oled_write_payload(0x40U, zero_page, OLED_WIDTH);
    }
}

/**
 * @brief 显示一个 ASCII 字符。
 *
 * 使用逐飞公共字库 ascii_font_6x8 / ascii_font_8x16。
 * sizey=16 时，16 字节字模正好跨两个 OLED page。
 */
void OLED_ShowChar(uint8 x, uint8 y, uint8 chr, uint8 sizey)
{
    uint8 font_index;

    if ((chr < 0x20U) || (chr > 0x7EU))
    {
        chr = (uint8)' ';
    }
    font_index = (uint8)(chr - 0x20U);

    if (sizey == 8U)
    {
        OLED_Set_Pos(x, y);
        oled_write_payload(0x40U, ascii_font_6x8[font_index], 6);
    }
    else if (sizey == 16U)
    {
        OLED_Set_Pos(x, y);
        oled_write_payload(0x40U, &ascii_font_8x16[font_index][0], 8);
        OLED_Set_Pos(x, (uint8)(y + 1U));
        oled_write_payload(0x40U, &ascii_font_8x16[font_index][8], 8);
    }
}

static uint32 oled_pow10(uint8 n)
{
    uint32 result = 1;
    while (n--)
    {
        result *= 10U;
    }
    return result;
}

void OLED_ShowNum(uint8 x, uint8 y, uint32 num, uint8 len, uint8 sizey)
{
    uint8 t;
    uint8 temp;
    uint8 start_show = 0;
    uint8 char_width = (sizey == 8U) ? 6U : 8U;

    if ((len == 0U) || (len > 10U))
    {
        return;
    }

    for (t = 0; t < len; t++)
    {
        temp = (uint8)((num / oled_pow10((uint8)(len - t - 1U))) % 10U);
        if ((start_show == 0U) && (t < (len - 1U)) && (temp == 0U))
        {
            OLED_ShowChar((uint8)(x + char_width * t), y, (uint8)' ', sizey);
        }
        else
        {
            start_show = 1;
            OLED_ShowChar((uint8)(x + char_width * t), y, (uint8)('0' + temp), sizey);
        }
    }
}

void OLED_ShowString(uint8 x, uint8 y, uint8 *chr, uint8 sizey)
{
    uint8 char_width = (sizey == 8U) ? 6U : 8U;

    while (*chr != '\0')
    {
        OLED_ShowChar(x, y, *chr++, sizey);
        x = (uint8)(x + char_width);
    }
}

/**
 * @brief 显示逐飞字库中的 16x16 汉字。
 *
 * 原应用没有使用汉字显示；此接口为保持 OLED 模块完整性而提供。
 */
void OLED_ShowChinese(uint8 x, uint8 y, uint8 no, uint8 sizey)
{
    if (sizey != 16U)
    {
        return;
    }

    OLED_Set_Pos(x, y);
    oled_write_payload(0x40U, &oled_16x16_chinese[no][0], 8);
    OLED_Set_Pos(x, (uint8)(y + 1U));
    oled_write_payload(0x40U, &oled_16x16_chinese[no][8], 8);
}

void OLED_DrawBMP(uint8 x, uint8 y, uint8 sizex, uint8 sizey, uint8 *bmp)
{
    uint16 index = 0;
    uint8 pages;
    uint8 i;
    uint8 j;

    pages = (uint8)(sizey / 8U + ((sizey % 8U) ? 1U : 0U));
    for (i = 0; i < pages; i++)
    {
        OLED_Set_Pos(x, (uint8)(y + i));
        for (j = 0; j < sizex; j++)
        {
            OLED_WR_Byte(bmp[index++], OLED_DATA);
        }
    }
}

/**
 * @brief SSD1306 初始化序列，命令与原工程相同。
 */
void OLED_Init(void)
{
    soft_iic_init(&oled_iic, OLED_IIC_ADDRESS, OLED_SOFT_IIC_DELAY,
                  OLED_SCL_PIN, OLED_SDA_PIN);

    system_delay_ms(200);

    OLED_WR_Byte(0xAE, OLED_CMD);
    OLED_WR_Byte(0x00, OLED_CMD);
    OLED_WR_Byte(0x10, OLED_CMD);
    OLED_WR_Byte(0x40, OLED_CMD);
    OLED_WR_Byte(0x81, OLED_CMD);
    OLED_WR_Byte(0xCF, OLED_CMD);
    OLED_WR_Byte(0xA1, OLED_CMD);
    OLED_WR_Byte(0xC8, OLED_CMD);
    OLED_WR_Byte(0xA6, OLED_CMD);
    OLED_WR_Byte(0xA8, OLED_CMD);
    OLED_WR_Byte(0x3F, OLED_CMD);
    OLED_WR_Byte(0xD3, OLED_CMD);
    OLED_WR_Byte(0x00, OLED_CMD);
    OLED_WR_Byte(0xD5, OLED_CMD);
    OLED_WR_Byte(0x80, OLED_CMD);
    OLED_WR_Byte(0xD9, OLED_CMD);
    OLED_WR_Byte(0xF1, OLED_CMD);
    OLED_WR_Byte(0xDA, OLED_CMD);
    OLED_WR_Byte(0x12, OLED_CMD);
    OLED_WR_Byte(0xDB, OLED_CMD);
    OLED_WR_Byte(0x40, OLED_CMD);
    OLED_WR_Byte(0x20, OLED_CMD);
    OLED_WR_Byte(0x02, OLED_CMD);
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x14, OLED_CMD);
    OLED_WR_Byte(0xA4, OLED_CMD);
    OLED_WR_Byte(0xA6, OLED_CMD);

    OLED_Clear();
    OLED_WR_Byte(0xAF, OLED_CMD);
}

void OLED_ShowFloatStr(uint8 x, uint8 y, float num, uint8 sizey)
{
    char buf[16];
    sprintf(buf, "%.2f", num);          // 保留 2 位小数
    OLED_ShowString(x, y, (uint8 *)buf, sizey);
}

void OLED_ShowBin8(uint8 x, uint8 y, uint8 mask, uint8 sizey)
{
    uint8 char_width = (sizey == 8U) ? 6U : 8U;
    uint8 i;

    for (i = 0; i < 8U; i++)
    {
        /* 从最高位(bit7)开始取，保证 MSB 在左 */
        uint8 bit = (mask & (0x80U >> i)) ? '1' : '0';
        OLED_ShowChar((uint8)(x + char_width * i), y, bit, sizey);
    }
}