/**
 * @file touch_debug.c
 * @brief 触摸调试页面 — 显示PEN状态/原始ADC/屏幕坐标/十字光标
 *
 *  绕过GUI触控分发, 直接从 touch_read_xy() 读取并显示:
 *    - PEN引脚电平 (HIGH=未触摸, LOW=触摸中)
 *    - 原始X/Y ADC值 (0-4095)
 *    - 校准后屏幕坐标 (0-239, 0-319)
 *    - 红色十字光标 + 黄色圆圈 (触摸位置可视化)
 *    - Back按钮 → 切回主表盘
 */

#include "touch_debug.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/TOUCH/touch.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include <stdio.h>
#include <string.h>

#define PAGE_TOUCHDEBUG  10

static gui_page_t td_page;
static gui_ctrl_t td_ctrls[6];

static uint16_t last_raw_x = 0, last_raw_y = 0;
static int16_t  last_screen_x = -1, last_screen_y = -1;

/** @brief 占位Back回调 (实际Back由td_render直接检测) */
static void td_back(gui_ctrl_t *c) { gui_go_back(); }

/* ==================================================================
 * td_render
 * 功能: 每帧渲染调试信息
 *       1. 读取PEN状态 (T_PEN_READ)
 *       2. 读取原始ADC值 (touch_read_xy, 绕过中断)
 *       3. 手动计算屏幕坐标 (与touch.c校准一致)
 *       4. 绘制十字光标 + Back按钮
 *       5. 检测Back按钮区域 → gui_switch_page(1)
 *
 * 输入: page — 调试页面
 * 输出: 无 (直接写LCD)
 *
 * 注意: 此函数每~10ms调用一次, 有自己的Back按钮检测
 *       (绕过gui_dispatch_touch, 因为调试页需要每帧刷新)
 * ================================================================== */
static void td_render(gui_page_t *page)
{
    char buf[40];
    uint16_t raw_x, raw_y;
    uint8_t pressed;
    static uint8_t back_pressed = 0;

    lcd_clear(GUI_BG_COLOR);

    /* 标题 */
    lcd_show_string(5, 5, 235, 25, 16, "TOUCH DEBUG", GUI_TIME_COLOR);

    /* 读取触摸原始值 (绕过touch_scan, 直接SPI读写) */
    pressed = touch_read_xy(&raw_x, &raw_y);

    /* PEN引脚状态: LOW=触摸中(绿色), HIGH=未触摸(灰色) */
    sprintf(buf, "PEN: %s", T_PEN_READ() ? "HIGH" : "LOW");
    lcd_show_string(10, 35, 230, 55, 16, buf, T_PEN_READ() == 0 ? GREEN : GUI_DATE_COLOR);

    /* 原始ADC值 (触摸中→显示数值, 未触摸→显示----) */
    if (pressed)
    {
        sprintf(buf, "ADC: X=%04d Y=%04d", raw_x, raw_y);
        lcd_show_string(10, 55, 230, 75, 16, buf, GREEN);
        last_raw_x = raw_x;
        last_raw_y = raw_y;
    }
    else
    {
        sprintf(buf, "ADC: X=---- Y=----");
        lcd_show_string(10, 55, 230, 75, 16, buf, GUI_DATE_COLOR);
    }

    /* 中断方式触摸状态 (对比参考) */
    sprintf(buf, "State: %s  Valid: %s",
            g_touch_data.state == TOUCH_STATE_PRESSED  ? "PRESS"  :
            g_touch_data.state == TOUCH_STATE_HOLD     ? "HOLD"   : "RELEASED",
            g_touch_data.valid ? "YES" : "NO");
    lcd_show_string(10, 80, 230, 100, 12, buf, GUI_DATE_COLOR);

    /* 屏幕坐标计算 (手动, 与touch_to_screen一致) + 十字光标 */
    if (pressed)
    {
        int32_t sx, sy;
        uint16_t cx, cy;
        uint16_t clamp_x = raw_x, clamp_y = raw_y;

        /* 钳位: 防越界 */
        if (clamp_x < 80)   clamp_x = 80;
        if (clamp_x > 1960) clamp_x = 1960;
        if (clamp_y < 40)   clamp_y = 40;
        if (clamp_y > 1900) clamp_y = 1900;

        /* 线性映射: ADC→屏幕 (X:0~239, Y:0~319) */
        sx = (int32_t)((clamp_x - 100) * 239 / 1840);
        sy = (int32_t)((clamp_y - 60) * 319 / 1810);

        if (sx < 0) sx = 0; if (sx > 239) sx = 239;
        if (sy < 0) sy = 0; if (sy > 319) sy = 319;
        cx = (uint16_t)sx;
        cy = (uint16_t)sy;

        sprintf(buf, "Screen: X=%03d Y=%03d", cx, cy);
        lcd_show_string(10, 100, 230, 118, 16, buf, GREEN);

        /* 十字光标: 红色横线+竖线, 黄色圆圈 */
        lcd_draw_hline(cx - 10, cy, 21, RED);
        for (int i = -10; i <= 10; i++)
            lcd_draw_point(cx, cy + i, RED);
        lcd_draw_circle(cx, cy, 5, YELLOW);
        last_screen_x = cx;
        last_screen_y = cy;

        /* Back按钮检测 (用ADC值, 避免坐标截断误差)
           Back按钮ADC范围: X:700~1340, Y:1400~1630 */
        if (raw_x >= 700 && raw_x <= 1340 && raw_y >= 1400 && raw_y <= 1630)
        {
            if (!back_pressed)
            {
                back_pressed = 1;
                gui_switch_page(1);
                return;
            }
        }
        else
        {
            back_pressed = 0;
        }
    }
    else
    {
        back_pressed = 0;
        if (last_screen_x >= 0)
        {
            sprintf(buf, "Screen: last=%03d,%03d", last_screen_x, last_screen_y);
            lcd_show_string(10, 100, 230, 118, 16, buf, GUI_DATE_COLOR);
        }
    }

    /* 校准状态 */
    if (g_touch_cal.magic == 0x5054)
    {
        sprintf(buf, "Cal: sx=%.3f sy=%.3f", g_touch_cal.x_scale, g_touch_cal.y_scale);
        lcd_show_string(10, 125, 230, 143, 12, buf, GREEN);
        sprintf(buf, "     ox=%d oy=%d", g_touch_cal.x_offset, g_touch_cal.y_offset);
        lcd_show_string(10, 143, 230, 160, 12, buf, GREEN);
    }
    else
    {
        lcd_show_string(10, 125, 230, 143, 12, "Cal: NOT CALIBRATED", RED);
    }

    /* 分割线 + 提示 */
    lcd_draw_hline(10, 170, 220, GUI_LINE_COLOR);
    lcd_show_string(10, 178, 230, 200, 12, "Touch screen to test", GUI_TIME_COLOR);
    lcd_show_string(10, 195, 230, 215, 12, "Press Back to exit", GUI_DATE_COLOR);

    /* Back按钮 (手动绘制, 因为on_render跳过控件渲染) */
    {
        uint32_t saved = g_back_color;
        g_back_color = GUI_BTN_BG;
        gui_draw_rounded_rect(80, 240, 80, 34, 5, GUI_BTN_BG, 1);
        gui_draw_rounded_rect(80, 240, 80, 34, 5, GUI_BTN_BORDER, 0);
        lcd_show_string(98, 248, 150, 268, 16, "Back", GUI_BTN_TEXT);
        g_back_color = saved;
    }
}

/* ==================================================================
 * td_on_touch
 * 功能: GUI框架触控回调 (备用路径)
 *       当EXTI中断正常时, gui_dispatch_touch调用此函数
 *       当前主要依赖td_render中的直接检测
 * ================================================================== */
static void td_on_touch(gui_page_t *page, gui_event_t ev, uint16_t x, uint16_t y)
{
    if (ev == GUI_EVENT_TOUCH_DOWN)
    {
        if (x >= 80 && x < 160 && y >= 240 && y < 274)
        {
            gui_go_back();
            return;
        }
    }
    page->needs_redraw = 1;
}

/* ==================================================================
 * touch_debug_create
 * 功能: 创建触摸调试页面, 注册到GUI
 *       只能调用一次 (td_created标志保护)
 * ================================================================== */
static uint8_t td_created = 0;
void touch_debug_create(void)
{
    if (td_created) return;
    td_created = 1;
    gui_ctrl_t *c = td_ctrls;

    gui_ctrl_init_label(&c[0], 5, 5, "TOUCH DEBUG", 16, GUI_TITLE_TEXT);
    gui_ctrl_init_label(&c[5], 10, 260, "", 12, GUI_DATE_COLOR);

    td_page.page_id    = PAGE_TOUCHDEBUG;
    td_page.controls   = td_ctrls;
    td_page.ctrl_count = 6;
    td_page.bg_color   = GUI_BG_COLOR;
    td_page.on_render  = td_render;
    td_page.on_touch   = td_on_touch;
    td_page.needs_redraw = 1;

    gui_register_page(&td_page);
}
