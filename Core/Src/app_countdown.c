/**
 * @file app_countdown.c
 * @brief 倒计时页面 — 设定时/分/秒, 支持暂停恢复, 到时蜂鸣报警
 *
 *  布局:
 *    ┌─────────────────────┐
 *    │     00:05:00        │ 倒计时显示 (32px)
 *    │  H:+ -  M:+ -  S:+ -│ 时/分/秒调节
 *    │  [Start]  [Reset]   │ 控制按钮
 *    │      [ Back ]       │ 返回
 *    └─────────────────────┘
 *
 *  状态机:
 *    SET(设置时间) → Start → RUNNING(倒数中) → =0 → ALARM(蜂鸣)
 *    RUNNING → Pause → PAUSED(保持剩余时间)
 *    PAUSED → Start → RUNNING(从暂停处继续, 不重置)
 *    ANY → Reset → SET(恢复默认00:05:00)
 */

#include "app_countdown.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include <stdio.h>
#include <string.h>

#define PAGE_COUNTDOWN  3

static gui_page_t cd_page;
static gui_ctrl_t cd_ctrls[14];

static uint8_t  cd_running = 0;         /* 1=正在倒计时 */
static uint8_t  cd_initialized = 0;     /* 1=已从设置值初始化倒计时 */
static uint32_t cd_remaining = 0;       /* 剩余秒数 */
static uint8_t  cd_set_h = 0, cd_set_m = 5, cd_set_s = 0;  /* 用户设置值 */

/**
 * @brief  刷新倒计时显示标签
 * 功能: 如果正在计时→显示cd_remaining; 否则→显示设置值
 */
static void cd_update_display(void)
{
    if (cd_running || cd_initialized)
    {
        uint32_t h = cd_remaining / 3600;
        uint32_t m = (cd_remaining % 3600) / 60;
        uint32_t s = cd_remaining % 60;
        sprintf(cd_ctrls[0].label, "%02d:%02d:%02d", (int)h, (int)m, (int)s);
    }
    else
    {
        sprintf(cd_ctrls[0].label, "%02d:%02d:%02d", cd_set_h, cd_set_m, cd_set_s);
    }
    cd_ctrls[0].draw(&cd_ctrls[0]);
}

/* ==== 时/分/秒 +/- 按钮 (仅在非计时状态可调) ==== */
static void cd_h_inc(gui_ctrl_t *c) { if (!cd_running) { cd_set_h = (cd_set_h + 1) % 24; cd_initialized = 0; cd_update_display(); } }
static void cd_h_dec(gui_ctrl_t *c) { if (!cd_running) { cd_set_h = (cd_set_h + 23) % 24; cd_initialized = 0; cd_update_display(); } }
static void cd_m_inc(gui_ctrl_t *c) { if (!cd_running) { cd_set_m = (cd_set_m + 1) % 60; cd_initialized = 0; cd_update_display(); } }
static void cd_m_dec(gui_ctrl_t *c) { if (!cd_running) { cd_set_m = (cd_set_m + 59) % 60; cd_initialized = 0; cd_update_display(); } }
static void cd_s_inc(gui_ctrl_t *c) { if (!cd_running) { cd_set_s = (cd_set_s + 1) % 60; cd_initialized = 0; cd_update_display(); } }
static void cd_s_dec(gui_ctrl_t *c) { if (!cd_running) { cd_set_s = (cd_set_s + 59) % 60; cd_initialized = 0; cd_update_display(); } }

/* ==================================================================
 * cd_tick_1s
 * 功能: 每秒递减cd_remaining, 刷新显示, 到零触发蜂鸣报警
 * 输入: page — 倒计时页面
 * 输出: 无
 * ================================================================== */
static void cd_tick_1s(gui_page_t *page)
{
    if (!cd_running) return;

    if (cd_remaining > 0)
    {
        cd_remaining--;
        cd_update_display();

        if (cd_remaining == 0)
        {
            cd_running = 0;
            cd_initialized = 0;
            beep_set(BEEP_ALARM);
            strcpy(cd_ctrls[1].label, "Start");
            cd_ctrls[1].bg_color = GUI_BTN_BG;
            cd_ctrls[1].draw(&cd_ctrls[1]);
        }
    }
}

/* ==================================================================
 * cd_start_click
 * 功能: Start/Pause按钮
 *       首次Start → 从设置值初始化cd_remaining → 开始倒计时
 *       暂停后Start → 从当前cd_remaining继续 (不重置!)
 *       Pause → 保持cd_remaining, 停止计时
 * 输入: c — 按钮控件
 * 输出: 无
 * ================================================================== */
static void cd_start_click(gui_ctrl_t *c)
{
    if (!cd_running)
    {
        if (!cd_initialized)
        {
            cd_remaining = cd_set_h * 3600U + cd_set_m * 60U + cd_set_s;
            if (cd_remaining == 0) return;
            cd_initialized = 1;
        }
        cd_running = 1;
        strcpy(c->label, "Pause");
        c->bg_color = RED;
        beep_set(BEEP_SHORT);
    }
    else
    {
        cd_running = 0;
        strcpy(c->label, "Start");
        c->bg_color = GUI_BTN_BG;
        beep_set(BEEP_SHORT);
    }
    c->draw(c);
}

/* ==================================================================
 * cd_reset_click
 * 功能: Reset按钮 → 停止计时, 恢复到默认设置值(00:05:00)
 * ================================================================== */
static void cd_reset_click(gui_ctrl_t *c)
{
    cd_running = 0;
    cd_initialized = 0;
    cd_remaining = 0;
    cd_set_h = 0; cd_set_m = 5; cd_set_s = 0;
    cd_update_display();
    strcpy(cd_ctrls[1].label, "Start");
    cd_ctrls[1].bg_color = GUI_BTN_BG;
    cd_ctrls[1].draw(&cd_ctrls[1]);
    beep_set(BEEP_SHORT);
}

/** @brief Back按钮 → 停止计时并返回表盘 */
static void cd_back_click(gui_ctrl_t *c) { cd_running = 0; gui_switch_page(1); }

/* ==================================================================
 * cd_on_touch — 滑动检测: 右滑→表盘
 * ================================================================== */
static void cd_on_touch(gui_page_t *page, gui_event_t ev, uint16_t x, uint16_t y)
{
    static uint16_t sx = 0, sy = 0;
    if (ev == GUI_EVENT_TOUCH_DOWN) { sx = x; sy = y; return; }
    if (ev == GUI_EVENT_TOUCH_UP) {
        int16_t dx = (int16_t)x - (int16_t)sx;
        if (dx > 20 && (y - sy) < 30 && (y - sy) > -30)
            gui_switch_page(1);  /* 右滑 → 表盘 */
    }
}

/* ==================================================================
 * app_countdown_create
 * 功能: 创建倒计时页面, 初始化控件, 注册到GUI
 *       只能调用一次 (cd_created标志保护)
 * ================================================================== */
static uint8_t cd_created = 0;
void app_countdown_create(void)
{
    if (cd_created) return;
    cd_created = 1;
    gui_ctrl_t *c = cd_ctrls;
    cd_set_h = 0; cd_set_m = 5; cd_set_s = 0;
    cd_initialized = 0;

    /* 倒计时显示 HH:MM:SS */
    gui_ctrl_init_label(&c[0], 0, 25, "00:05:00", 32, GUI_TIME_COLOR);
    c[0].x = (240 - 8 * 16) / 2;

    /* H: + - */
    gui_ctrl_init_button(&c[2],  15, 65, 30, 26, "+", 12, cd_h_inc);
    gui_ctrl_init_button(&c[3],  15, 92, 30, 26, "-", 12, cd_h_dec);
    gui_ctrl_init_label(&c[4],   52, 75, "H", 16, GUI_DATE_COLOR);

    /* M: + - */
    gui_ctrl_init_button(&c[5],  80, 65, 30, 26, "+", 12, cd_m_inc);
    gui_ctrl_init_button(&c[6],  80, 92, 30, 26, "-", 12, cd_m_dec);
    gui_ctrl_init_label(&c[7],  117, 75, "M", 16, GUI_DATE_COLOR);

    /* S: + - */
    gui_ctrl_init_button(&c[8],  145, 65, 30, 26, "+", 12, cd_s_inc);
    gui_ctrl_init_button(&c[9],  145, 92, 30, 26, "-", 12, cd_s_dec);
    gui_ctrl_init_label(&c[10], 182, 75, "S", 16, GUI_DATE_COLOR);

    /* Start/Pause + Reset */
    gui_ctrl_init_button(&c[1],  20, 130, 90, 44, "Start", 16, cd_start_click);
    gui_ctrl_init_button(&c[11], 130, 130, 90, 44, "Reset", 16, cd_reset_click);

    /* Back */
    gui_ctrl_init_button(&c[12], 80, 190, 80, 34, "Back", 16, cd_back_click);

    /* 标题分割线 */
    gui_ctrl_init_rect(&c[13], 0, 238, 240, 2, GUI_LINE_COLOR);

    cd_page.page_id    = PAGE_COUNTDOWN;
    cd_page.controls   = cd_ctrls;
    cd_page.ctrl_count = 14;
    cd_page.bg_color   = GUI_BG_COLOR;
    cd_page.on_tick_1s = cd_tick_1s;
    cd_page.on_touch   = cd_on_touch;

    gui_register_page(&cd_page);
}
