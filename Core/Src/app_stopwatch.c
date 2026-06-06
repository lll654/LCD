/**
 * @file app_stopwatch.c
 * @brief 秒表页面 — 精确到秒的计时器 (HH:MM:SS)
 *
 *  布局:
 *    ┌─────────────────────┐
 *    │     STOPWATCH       │ 标题
 *    ├─────────────────────┤
 *    │    00:00:00         │ 计时显示 (32px大字)
 *    │  [Start]  [Reset]   │ 控制按钮
 *    ├─────────────────────┤
 *    │  Press START begin  │ 提示
 *    │      [ Back ]       │ 返回
 *    └─────────────────────┘
 *
 *  状态机: IDLE → (Start) → RUNNING → (Pause) → PAUSED
 *          PAUSED → (Start) → RUNNING (从暂停处继续)
 *          ANY → (Reset) → IDLE (清零)
 */

#include "app_stopwatch.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include <stdio.h>
#include <string.h>

#define PAGE_STOPWATCH  2

static gui_page_t sw_page;
static gui_ctrl_t sw_ctrls[9];

static uint8_t  sw_running = 0;      /* 1=计时中, 0=暂停/停止 */
static uint32_t sw_elapsed = 0;      /* 已计时毫秒数 */
static uint32_t sw_last_tick = 0;    /* 上一次tick时刻 */

/* ==================================================================
 * sw_tick_100ms
 * 功能: 每100ms更新计时显示
 *       计时中→累加耗时→刷新HH:MM:SS
 * 输入: page — 秒表页面
 * 输出: 无
 * ================================================================== */
static void sw_tick_100ms(gui_page_t *page)
{
    if (!sw_running) return;

    uint32_t now = HAL_GetTick();
    sw_elapsed += (now - sw_last_tick);
    sw_last_tick = now;

    uint32_t sec = (sw_elapsed / 1000) % 60;
    uint32_t min = (sw_elapsed / 60000) % 60;
    uint32_t hr  = sw_elapsed / 3600000;

    sprintf(sw_ctrls[0].label, "%02d:%02d:%02d", (int)hr, (int)min, (int)sec);
    sw_ctrls[0].draw(&sw_ctrls[0]);

    if (sw_running)
    {
        strcpy(sw_ctrls[1].label, "Pause");
        sw_ctrls[1].bg_color = RED;
    }
}

/* ==================================================================
 * sw_start_click
 * 功能: Start/Pause按钮回调
 *       IDLE→开始计时; RUNNING→暂停; PAUSED→继续计时
 * 输入: c — 按钮控件
 * 输出: 无
 * ================================================================== */
static void sw_start_click(gui_ctrl_t *c)
{
    if (!sw_running)
    {
        sw_running = 1;
        sw_last_tick = HAL_GetTick();
        strcpy(c->label, "Pause");
        c->bg_color = RED;
        beep_set(BEEP_SHORT);
    }
    else
    {
        sw_running = 0;
        strcpy(c->label, "Start");
        c->bg_color = GUI_BTN_BG;
        beep_set(BEEP_SHORT);
    }
    c->draw(c);
}

/* ==================================================================
 * sw_reset_click
 * 功能: Reset按钮回调 → 停止计时并清零
 * ================================================================== */
static void sw_reset_click(gui_ctrl_t *c)
{
    sw_running = 0;
    sw_elapsed = 0;
    strcpy(sw_ctrls[0].label, "00:00:00");
    sw_ctrls[0].draw(&sw_ctrls[0]);
    strcpy(sw_ctrls[1].label, "Start");
    sw_ctrls[1].bg_color = GUI_BTN_BG;
    sw_ctrls[1].draw(&sw_ctrls[1]);
    beep_set(BEEP_SHORT);
}

/** @brief Back按钮 → 停止计时并返回表盘 */
static void sw_back_click(gui_ctrl_t *c)
{
    sw_running = 0;
    sw_elapsed = 0;
    gui_switch_page(1);  /* 直接回表盘, 不依赖栈 */
}

/* ==================================================================
 * sw_on_touch — 滑动检测: 左滑→表盘
 * ================================================================== */
static void sw_on_touch(gui_page_t *page, gui_event_t ev, uint16_t x, uint16_t y)
{
    static uint16_t sx = 0, sy = 0;
    if (ev == GUI_EVENT_TOUCH_DOWN) { sx = x; sy = y; return; }
    if (ev == GUI_EVENT_TOUCH_UP) {
        int16_t dx = (int16_t)x - (int16_t)sx;
        if (dx < -20 && (y - sy) < 30 && (y - sy) > -30)
            gui_switch_page(1);  /* 左滑 → 表盘 */
    }
}

/* ==================================================================
 * app_stopwatch_create
 * 功能: 创建秒表页面, 初始化控件, 注册到GUI
 *       只能调用一次 (sw_created标志保护)
 * ================================================================== */
static uint8_t sw_created = 0;
void app_stopwatch_create(void)
{
    if (sw_created) return;
    sw_created = 1;
    gui_ctrl_t *c = sw_ctrls;

    /* 计时显示 HH:MM:SS */
    gui_ctrl_init_label(&c[0], 0, 40, "00:00:00", 32, GUI_TIME_COLOR);
    c[0].x = (240 - 8 * 16) / 2;

    /* Start/Pause 按钮 */
    gui_ctrl_init_button(&c[1], 20, 100, 90, 44, "Start", 16, sw_start_click);

    /* Reset 按钮 */
    gui_ctrl_init_button(&c[2], 130, 100, 90, 44, "Reset", 16, sw_reset_click);

    /* 分割线 */
    gui_ctrl_init_rect(&c[3], 10, 160, 220, 2, GUI_LINE_COLOR);

    /* 提示文字 */
    gui_ctrl_init_label(&c[4], 10, 170, "Press START to begin", 12, GUI_DATE_COLOR);

    /* Back 按钮 */
    gui_ctrl_init_button(&c[5], 80, 210, 80, 34, "Back", 16, sw_back_click);

    /* 导航栏按钮 + 标题 */
    gui_ctrl_init_button(&c[6], 5,  283, 55, 34, "Watch", 12, sw_back_click);
    gui_ctrl_init_label(&c[7], 5, 5, "STOPWATCH", 16, GUI_TITLE_TEXT);
    gui_ctrl_init_rect(&c[8], 0, 25, 240, 2, GUI_LINE_COLOR);

    sw_page.page_id       = PAGE_STOPWATCH;
    sw_page.controls      = sw_ctrls;
    sw_page.ctrl_count    = 9;
    sw_page.bg_color      = GUI_BG_COLOR;
    sw_page.on_tick_100ms = sw_tick_100ms;
    sw_page.on_touch      = sw_on_touch;

    gui_register_page(&sw_page);
}
