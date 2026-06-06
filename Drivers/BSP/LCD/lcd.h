/**
 ****************************************************************************************************
 * @file        lcd.h
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2023-04-23
 * @brief       LCD驱动头文件
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 *
 * 实验平台:正点原子 M144Z-M4迷你系统板(STM32F407)
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 *
 ****************************************************************************************************
 */

#ifndef __LCD_H
#define __LCD_H

#include "../../SYSTEM/sys/sys.h"

/* LCD重要引脚定义
 * LCD D0~D15直接在函数lcd_init()中定义
 */
#define LCD_WR_GPIO_PORT            GPIOD
#define LCD_WR_GPIO_PIN             GPIO_PIN_5
#define LCD_WR_GPIO_AF              GPIO_AF12_FSMC
#define LCD_WR_GPIO_CLK_ENABLE()    do { __HAL_RCC_GPIOD_CLK_ENABLE(); } while (0)

#define LCD_RD_GPIO_PORT            GPIOD
#define LCD_RD_GPIO_PIN             GPIO_PIN_4
#define LCD_RD_GPIO_AF              GPIO_AF12_FSMC
#define LCD_RD_GPIO_CLK_ENABLE()    do { __HAL_RCC_GPIOD_CLK_ENABLE(); } while (0)

#define LCD_BL_GPIO_PORT            GPIOB
#define LCD_BL_GPIO_PIN             GPIO_PIN_15
#define LCD_BL_GPIO_CLK_ENABLE()    do { __HAL_RCC_GPIOB_CLK_ENABLE(); } while (0)

#define LCD_CS_GPIO_PORT            GPIOG
#define LCD_CS_GPIO_PIN             GPIO_PIN_12
#define LCD_CS_GPIO_AF              GPIO_AF12_FSMC
#define LCD_CS_GPIO_CLK_ENABLE()    do { __HAL_RCC_GPIOG_CLK_ENABLE(); } while (0)

#define LCD_RS_GPIO_PORT            GPIOF
#define LCD_RS_GPIO_PIN             GPIO_PIN_12
#define LCD_RS_GPIO_AF              GPIO_AF12_FSMC
#define LCD_RS_GPIO_CLK_ENABLE()    do { __HAL_RCC_GPIOF_CLK_ENABLE(); } while (0)

/* LCD引脚操作 */
#define LCD_BL(x)                   do { (x) ? \
                                        HAL_GPIO_WritePin(LCD_BL_GPIO_PORT, LCD_BL_GPIO_PIN, GPIO_PIN_SET): \
                                        HAL_GPIO_WritePin(LCD_BL_GPIO_PORT, LCD_BL_GPIO_PIN, GPIO_PIN_RESET); \
                                    } while (0)

/* FSMC相关参数定义
 * 默认通过FSMC的存储区1来控制LCD，存储区1有4个片选(FSMC_NE1~4)，对应FSMC存储区1~4区
 */
#define LCD_FSMC_NEX                4       /* 使用FSMC_NE4连接LCD_CS，范围1~4 */
#define LCD_FSMC_AX                 6       /* 使用FSMC_A6连接LCD_RS，范围0~25 */

/* LCD地址结构体 */
typedef struct
{
    volatile uint16_t LCD_REG;
    volatile uint16_t LCD_RAM;
} LCD_TypeDef;

/* LCD_BASE的详细计算方法:
 * 一般使用FSMC的存储块1(Bank1)来驱动TFTLCD液晶屏(MCU屏)，存储块1地址范围总大小为256MB，均分成4个区:
 * 存储块1区1(FSMC_NE1)地址范围: 0x60000000~0x63FFFFFF
 * 存储块1区2(FSMC_NE2)地址范围: 0x64000000~0x67FFFFFF
 * 存储块1区3(FSMC_NE3)地址范围: 0x68000000~0x6BFFFFFF
 * 存储块1区4(FSMC_NE4)地址范围: 0x6C000000~0x6FFFFFFF
 *
 * 需要根据硬件连接方式选择合适的片选(连接LCD_CS)和地址线(连接LCD_RS)
 * 正点原子 M144Z-M4迷你系统板(STM32F407)使用FSMC_NE4连接LCD_CS，FSMC_A6连接LCD_RS，16位数据线
 *
 * 通用计算公式: LCD_CS接片选FSMC_NEx(x=1~4), LCD_RS接地址线FSMC_Ay(y=0~25), 则:
 * LCD_BASE = (0x60000000 + (0x4000000 * (x - 1))) | ((1 << y) * 2 - 2)
 */
#define LCD_BASE                    (uint32_t)((0x60000000 + (0x4000000 * (LCD_FSMC_NEX - 1))) | (((1 << LCD_FSMC_AX) * 2) - 2))
#define LCD                         ((LCD_TypeDef *)LCD_BASE)

/* LCD重要参数 */
typedef struct
{
    uint16_t width;                         /* LCD宽度 */
    uint16_t height;                        /* LCD高度 */
    uint16_t id;                            /* LCD ID */
    uint8_t dir;                            /* 横屏/竖屏标志位: 0,竖屏; 1,横屏 */
    uint16_t wramcmd;                       /* 开始写GRAM指令 */
    uint16_t setxcmd;                       /* 设置X坐标指令 */
    uint16_t setycmd;                       /* 设置Y坐标指令 */
} _lcd_dev;

/* LCD参数 */
extern _lcd_dev lcddev;

/* LCD扫描方向 */
#define L2R_U2D                     0       /* 从左到右,从上到下 */
#define L2R_D2U                     1       /* 从左到右,从下到上 */
#define R2L_U2D                     2       /* 从右到左,从上到下 */
#define R2L_D2U                     3       /* 从右到左,从下到上 */
#define U2D_L2R                     4       /* 从上到下,从左到右 */
#define U2D_R2L                     5       /* 从上到下,从右到左 */
#define D2U_L2R                     6       /* 从下到上,从左到右 */
#define D2U_R2L                     7       /* 从下到上,从右到左 */
#define DFT_SCAN_DIR                L2R_U2D /* 默认的扫描方向 */

/* 颜色定义 */
#define WHITE                       0xFFFF
#define BLACK                       0x0000
#define RED                         0xF800
#define GREEN                       0x07E0
#define BLUE                        0x001F
#define MAGENTA                     0xF81F
#define YELLOW                      0xFFE0
#define CYAN                        0x07FF
#define BROWN                       0xBC40
#define BRRED                       0xFC07
#define GRAY                        0x8430
#define DARKBLUE                    0x01CF
#define LIGHTBLUE                   0x7D7C
#define GRAYBLUE                    0x5458
#define LIGHTGREEN                  0x841F
#define LGRAY                       0xC618
#define LGRAYBLUE                   0xA651
#define LBBLUE                      0x2B12

/* SSD1963配置参数 */
#define SSD_HOR_RESOLUTION          800
#define SSD_VER_RESOLUTION          480
#define SSD_HOR_PULSE_WIDTH         1
#define SSD_HOR_BACK_PORCH          46
#define SSD_HOR_FRONT_PORCH         210
#define SSD_VER_PULSE_WIDTH         1
#define SSD_VER_BACK_PORCH          23
#define SSD_VER_FRONT_PORCH         22
#define SSD_HT                      (SSD_HOR_RESOLUTION + SSD_HOR_BACK_PORCH + SSD_HOR_FRONT_PORCH)
#define SSD_HPS                     (SSD_HOR_BACK_PORCH)
#define SSD_VT                      (SSD_VER_RESOLUTION + SSD_VER_BACK_PORCH + SSD_VER_FRONT_PORCH)
#define SSD_VPS                     (SSD_VER_BACK_PORCH)

/* 刷LCD时的背景色 */
extern uint32_t g_back_color;

/* 函数声明 */
void lcd_wr_data(volatile uint16_t data);
void lcd_wr_regno(volatile uint16_t regno);
void lcd_write_reg(uint16_t regno, uint16_t data);

void lcd_init(void);
void lcd_display_on(void);
void lcd_display_off(void);
void lcd_scan_dir(uint8_t dir);
void lcd_display_dir(uint8_t dir);
void lcd_ssd_backlight_set(uint8_t pwm);

void lcd_write_ram_prepare(void);
void lcd_set_cursor(uint16_t x, uint16_t y);
void lcd_set_window(uint16_t sx, uint16_t sy, uint16_t width, uint16_t height);

void lcd_draw_point(uint16_t x, uint16_t y, uint32_t color);
uint32_t lcd_read_point(uint16_t x, uint16_t y);
void lcd_clear(uint16_t color);
void lcd_fill(uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey, uint32_t color);
void lcd_color_fill(uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey, uint16_t *color);
void lcd_draw_line(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color);
void lcd_draw_hline(uint16_t x, uint16_t y, uint16_t len, uint16_t color);
void lcd_draw_rectangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color);
void lcd_draw_circle(uint16_t x0, uint16_t y0, uint8_t r, uint16_t color);
void lcd_fill_circle(uint16_t x, uint16_t y, uint16_t r, uint16_t color);

void lcd_show_char(uint16_t x, uint16_t y, char chr, uint8_t size, uint8_t mode, uint16_t color);
void lcd_show_num(uint16_t x, uint16_t y, uint32_t num, uint8_t len, uint8_t size, uint16_t color);
void lcd_show_xnum(uint16_t x, uint16_t y, uint32_t num, uint8_t len, uint8_t size, uint8_t mode, uint16_t color);
void lcd_show_string(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint8_t size, char *p, uint16_t color);

#endif
