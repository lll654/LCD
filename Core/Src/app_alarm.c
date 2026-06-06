/**
 * @file        app_alarm.c
 * @brief       闹钟设置页面 — 设定时/分, 开关闹钟, 到时蜂鸣
 *
 *  布局:
 *    ┌─────────────────────┐
 *    │      07:00          │ 闹钟时间显示
 *    │   H: + -   M: + -   │ 时/分调节
 *    │     [ ON/OFF ]      │ 闹钟开关切换
 *    │     [  Back  ]      │ 返回表盘
 *    └─────────────────────┘
 */

#include "app_alarm.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/RTC/rtc.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include <stdio.h>
#include <string.h>

#define PAGE_ALARM  4

static gui_page_t alarm_page;
static gui_ctrl_t alarm_ctrls[9];

/** 闹钟配置 (默认7:00, 未启用) */
static rtc_alarm_t alarm_cfg = {7, 0, 0, 0};

/**
 * @brief  更新闹钟显示并同步到RTC硬件
 *         读取 alarm_cfg 刷新屏幕上的时间标签, 然后写入RTC闹钟寄存器
 */
static void alm_update(void)
{
    sprintf(alarm_ctrls[0].label, "%02d:%02d", alarm_cfg.hour, alarm_cfg.minute);
    alarm_ctrls[0].draw(&alarm_ctrls[0]);

    alarm_cfg.enabled = gui.alarm_on;
    rtc_set_alarm(&alarm_cfg);
}

/** @brief 闹钟时 +1 (0-23循环) */
static void alm_h_inc(gui_ctrl_t *c) { alarm_cfg.hour = (alarm_cfg.hour + 1) % 24; alm_update(); }
/** @brief 闹钟时 -1 (0-23循环) */
static void alm_h_dec(gui_ctrl_t *c) { alarm_cfg.hour = (alarm_cfg.hour + 23) % 24; alm_update(); }
/** @brief 闹钟分 +1 (0-59循环) */
static void alm_m_inc(gui_ctrl_t *c) { alarm_cfg.minute = (alarm_cfg.minute + 1) % 60; alm_update(); }
/** @brief 闹钟分 -1 (0-59循环) */
static void alm_m_dec(gui_ctrl_t *c) { alarm_cfg.minute = (alarm_cfg.minute + 59) % 60; alm_update(); }

/**
 * @brief  切换闹钟开关状态
 *         ON → 写入RTC闹钟使能; OFF → 关闭闹钟中断
 */
static void alm_toggle(gui_ctrl_t *c)
{
    gui.alarm_on = !gui.alarm_on;
    alarm_cfg.enabled = gui.alarm_on;
    rtc_set_alarm(&alarm_cfg);

    if (gui.alarm_on)
    {
        strcpy(c->label, "ON");
        c->bg_color = RED;
    }
    else
    {
        strcpy(c->label, "OFF");
        c->bg_color = GUI_BTN_BG;
        rtc_alarm_enable(0);
    }
    c->draw(c);
    beep_set(BEEP_SHORT);
}

/** @brief 返回表盘 */
static void alm_back(gui_ctrl_t *c) { gui_go_back(); }

/** @brief 仅首次调用创建页面 (防重复注册) */
static uint8_t alarm_created = 0;

/**
 * @brief  创建闹钟页面, 注册到GUI框架
 * @note   只能调用一次 (内部有 created 标志保护)
 */
void app_alarm_create(void)
{
    if (alarm_created) return;
    alarm_created = 1;
    gui_ctrl_t *c = alarm_ctrls;

    /* 从RTC读取当前闹钟配置 */
    rtc_get_alarm(&alarm_cfg);

    /* 闹钟时间显示 HH:MM */
    gui_ctrl_init_label(&c[0], 0, 35, "07:00", 32, GUI_TIME_COLOR);
    c[0].x = (240 - 5 * 16) / 2;
    sprintf(c[0].label, "%02d:%02d", alarm_cfg.hour, alarm_cfg.minute);

    /* H: + - */
    gui_ctrl_init_button(&c[1], 30,  75, 30, 26, "+", 12, alm_h_inc);
    gui_ctrl_init_button(&c[2], 30, 102, 30, 26, "-", 12, alm_h_dec);
    gui_ctrl_init_label(&c[3], 67, 82, "H", 16, GUI_DATE_COLOR);

    /* M: + - */
    gui_ctrl_init_button(&c[4], 100, 75, 30, 26, "+", 12, alm_m_inc);
    gui_ctrl_init_button(&c[5], 100,102, 30, 26, "-", 12, alm_m_dec);
    gui_ctrl_init_label(&c[6], 137, 82, "M", 16, GUI_DATE_COLOR);

    /* ON/OFF 开关按钮 */
    gui_ctrl_init_button(&c[7], 80, 140, 80, 44,
                         gui.alarm_on ? "ON" : "OFF", 16, alm_toggle);
    if (gui.alarm_on) c[7].bg_color = RED;

    /* Back 返回按钮 */
    gui_ctrl_init_button(&c[8], 80, 200, 80, 34, "Back", 16, alm_back);

    alarm_page.page_id    = PAGE_ALARM;
    alarm_page.controls   = alarm_ctrls;
    alarm_page.ctrl_count = 9;
    alarm_page.bg_color   = GUI_BG_COLOR;
    alarm_page.on_tick_1s = NULL;

    gui_register_page(&alarm_page);
}
