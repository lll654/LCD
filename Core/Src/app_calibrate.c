/**
 ****************************************************************************************************
 * @file        app_calibrate.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.1
 * @date        2026-06-05
 * @brief       触摸校准页面 (2点法, 修复文字可见性+Back按钮)
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 */

#include "app_calibrate.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/TOUCH/touch.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include <stdio.h>

#define PAGE_CALIBRATE  6

/* 全局背景色引用 */
extern uint32_t g_back_color;

static gui_page_t cal_page;
static gui_ctrl_t cal_ctrls[2];  /* 只保留占位, Back由on_touch处理 */

/* 校准点坐标 */
#define CAL_P1_X    30
#define CAL_P1_Y    30
#define CAL_P2_X    210
#define CAL_P2_Y    290

static uint8_t  cal_step = 0;
static uint16_t cal_raw_x1, cal_raw_y1;
static uint16_t cal_raw_x2, cal_raw_y2;

/**
 * @brief   页面触摸回调: 捕获校准点 + Back按钮
 */
static void cal_on_touch(gui_page_t *page, gui_event_t ev, uint16_t x, uint16_t y)
{
    if (ev != GUI_EVENT_TOUCH_DOWN) return;

    /* Back按钮: 绘制在(80, 225) 宽80 高34 */
    if (x >= 75 && x < 165 && y >= 220 && y < 265)
    {
        cal_step = 0;
        gui_go_back();
        return;
    }

    if (cal_step == 0)
    {
        cal_raw_x1 = x * 1840 / 239 + 100;
        cal_raw_y1 = y * 1810 / 319 + 60;
        cal_step = 1;
        page->needs_redraw = 1;
        beep_set(BEEP_SHORT);
    }
    else if (cal_step == 1)
    {
        cal_raw_x2 = x * 1840 / 239 + 100;
        cal_raw_y2 = y * 1810 / 319 + 60;
        cal_step = 2;

        touch_set_cal(CAL_P1_X, CAL_P1_Y, CAL_P2_X, CAL_P2_Y,
                      cal_raw_x1, cal_raw_y1, cal_raw_x2, cal_raw_y2);
        touch_save_cal();
        page->needs_redraw = 1;
        beep_set(BEEP_LONG);
    }
}

static void cal_draw_cross(uint16_t cx, uint16_t cy, uint16_t color)
{
    lcd_draw_hline(cx - 15, cy, 31, color);
    lcd_draw_line(cx, cy - 15, cx, cy + 15, color);
    lcd_draw_circle(cx, cy, 8, color);
}

static void cal_on_enter(gui_page_t *page)
{
    cal_step = 0;
    page->needs_redraw = 1;
}

static void cal_render(gui_page_t *page)
{
    if (!page->needs_redraw) return;

    g_back_color = GUI_BG_COLOR;  /* 关键: 设置文字背景色 */
    lcd_clear(GUI_BG_COLOR);

    /* 标题 */
    lcd_show_string(5, 5, 235, 25, 16, "CALIBRATION", GUI_TITLE_TEXT);

    if (cal_step == 0)
    {
        lcd_show_string(10, 60, 220, 85, 16, "Touch point 1", GUI_TIME_COLOR);
        cal_draw_cross(CAL_P1_X, CAL_P1_Y, RED);
    }
    else if (cal_step == 1)
    {
        lcd_show_string(10, 60, 220, 85, 16, "Touch point 2", GUI_TIME_COLOR);
        cal_draw_cross(CAL_P2_X, CAL_P2_Y, RED);
    }
    else
    {
        lcd_show_string(20, 80, 200, 105, 16, "Calibration OK!", GREEN);
        lcd_show_string(20, 120, 200, 145, 16, "Touch Back below", GUI_DATE_COLOR);
    }

    /* 手动绘制Back按钮 */
    {
        uint32_t saved = g_back_color;
        g_back_color = GUI_BTN_BG;
        gui_draw_rounded_rect(80, 225, 80, 34, 5, GUI_BTN_BG, 1);
        gui_draw_rounded_rect(80, 225, 80, 34, 5, GUI_BTN_BORDER, 0);
        lcd_show_string(98, 233, 150, 253, 16, "Back", GUI_BTN_TEXT);
        g_back_color = saved;
    }

    page->needs_redraw = 0;
}

static uint8_t cal_created = 0;
void app_calibrate_create(void)
{
    if (cal_created) return;
    cal_created = 1;
    gui_ctrl_t *c = cal_ctrls;

    /* 占位控件 (Back按钮由on_touch+cal_render手动处理) */
    gui_ctrl_init_label(&c[0], 5, 5, "", 12, GUI_DATE_COLOR);
    gui_ctrl_init_label(&c[1], 5, 5, "", 12, GUI_DATE_COLOR);

    cal_page.page_id    = PAGE_CALIBRATE;
    cal_page.controls   = cal_ctrls;
    cal_page.ctrl_count = 2;
    cal_page.bg_color   = GUI_BG_COLOR;
    cal_page.on_enter   = cal_on_enter;
    cal_page.on_render  = cal_render;
    cal_page.on_touch   = cal_on_touch;
    cal_page.on_tick_1s = NULL;

    gui_register_page(&cal_page);
}
