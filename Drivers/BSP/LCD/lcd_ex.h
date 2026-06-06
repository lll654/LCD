/**
 ****************************************************************************************************
 * @file        lcd_ex.h
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2023-04-23
 * @brief       LCD扩展驱动头文件（各控制器初始化声明）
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

#ifndef __LCD_EX_H
#define __LCD_EX_H

void lcd_ex_st7789_reginit(void);
void lcd_ex_st7796_reginit(void);
void lcd_ex_ili9341_reginit(void);
void lcd_ex_nt35310_reginit(void);
void lcd_ex_nt35510_reginit(void);
void lcd_ex_ssd1963_reginit(void);
void lcd_ex_ili9806_reginit(void);

#endif
