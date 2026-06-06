/**
 * @file app_watch.c
 * @brief 主表盘 — 状态栏 + 大时间 + 日期 + 页点 + 快捷卡片 + 左右滑
 *
 *  布局:
 *    ┌──────────────────────┐
 *    │ 80%     Mon 06/06   │ 状态栏
 *    ├──────────────────────┤
 *    │      10:38:45        │ 大时间 (白色卡片底色)
 *    │   June 06, 2026      │
 *    │      Monday          │
 *    │   ●  ○  ○           │ 页点(秒表·表盘·倒计时)
 *    │ [⏱秒表][⏳倒计][🔔闹钟]│ 快捷卡片
 *    └──────────────────────┘
 *
 *  滑动: 左滑→倒计时  右滑→秒表
 */

#include "app_watch.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/RTC/rtc.h"
#include "app_stopwatch.h"
#include "app_countdown.h"
#include "app_alarm.h"
#include "app_settings.h"
#include "touch_debug.h"
#include <stdio.h>
#include <string.h>

#define PAGE_WATCH      1
#define WATCH_CTRLS     5

static gui_page_t watch_page;
static gui_ctrl_t watch_ctrls[WATCH_CTRLS];
static const char *week_str[] = {"", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

/* 滑动检测 */
static uint16_t swipe_start_x = 0, swipe_start_y = 0;
static uint8_t  swipe_active = 0;

/* ==================================================================
 * 图标绘制 (LCD基本图形组合)
 * ================================================================== */

/** @brief 电池图标 x,y 处 宽14高7 + 正极凸起, level=0~100 */
static void draw_battery(uint16_t x, uint16_t y, uint8_t level, uint16_t color)
{
    uint8_t fill_w = (uint8_t)(level * 10 / 100);
    lcd_draw_rectangle(x, y, 14, 7, color);
    lcd_fill(x+14, y+2, x+15, y+4, color);
    if (fill_w > 0)
        lcd_fill(x+2, y+2, x+1+fill_w, y+4, (level > 20) ? GREEN : RED);
}

/** @brief 齿轮图标 中心cx,cy 半径r */
static void draw_gear(uint16_t cx, uint16_t cy, uint8_t r, uint16_t color)
{
    lcd_draw_circle(cx, cy, r, color);
    lcd_fill_circle(cx, cy, r-3, GUI_BG_COLOR);
    for (int i = 0; i < 6; i++) {
        lcd_draw_line(cx, cy-r-1, cx, cy-r+1, color);
    }
}

/** @brief 秒表图标: 圆+指针线 */
static void draw_stopwatch_icon(uint16_t cx, uint16_t cy, uint8_t r, uint16_t color)
{
    lcd_draw_circle(cx, cy, r, color);
    lcd_draw_line(cx, cy, cx, cy-r+2, color);
    lcd_draw_line(cx, cy, cx+r-2, cy, color);
}

/** @brief 沙漏图标: 两个三角形对顶 */
static void draw_hourglass_icon(uint16_t cx, uint16_t cy, uint8_t s, uint16_t color)
{
    lcd_draw_line(cx-s, cy-s, cx+s, cy-s, color);
    lcd_draw_line(cx-s, cy-s, cx,   cy,   color);
    lcd_draw_line(cx+s, cy-s, cx,   cy,   color);
    lcd_draw_line(cx-s, cy+s, cx+s, cy+s, color);
    lcd_draw_line(cx-s, cy+s, cx,   cy,   color);
    lcd_draw_line(cx+s, cy+s, cx,   cy,   color);
}

/** @brief 铃铛图标 */
static void draw_bell_icon(uint16_t cx, uint16_t cy, uint8_t s, uint16_t color)
{
    lcd_draw_hline(cx-s+1, cy-s, s*2-2, color);
    lcd_draw_line(cx-s, cy-s+2, cx-s, cy, color);
    lcd_draw_line(cx+s, cy-s+2, cx+s, cy, color);
    lcd_draw_line(cx-s, cy, cx+s, cy, color);
    lcd_draw_line(cx-s+2, cy+s, cx+s-2, cy+s, color);
    lcd_fill_circle(cx, cy+s+1, 2, color);
}

/** @brief 左箭头 */
static void draw_left_arrow(uint16_t x, uint16_t y, uint8_t s, uint16_t color)
{
    lcd_draw_line(x+s, y, x, y+s, color);
    lcd_draw_line(x, y+s, x+s, y+s*2, color);
}

/** @brief 右箭头 */
static void draw_right_arrow(uint16_t x, uint16_t y, uint8_t s, uint16_t color)
{
    lcd_draw_line(x, y, x+s, y+s, color);
    lcd_draw_line(x+s, y+s, x, y+s*2, color);
}

/** @brief 页指示点: n个圆点, current高亮 */
static void draw_page_dots(uint16_t y, uint8_t count, uint8_t current)
{
    uint8_t spacing = 24;
    uint16_t start_x = (240 - count * spacing) / 2 + 12;
    for (uint8_t i = 0; i < count; i++) {
        uint16_t cx = start_x + i * spacing;
        if (i == current) {
            lcd_fill_circle(cx, y, 5, GUI_NAV_DOT_ACTIVE);
        } else {
            lcd_draw_circle(cx, y, 5, GUI_NAV_DOT);
        }
    }
}

/* ==================================================================
 * 导航回调
 * ================================================================== */
static void nav_stopwatch(gui_ctrl_t *c) { app_stopwatch_create(); gui_switch_page(2); }
static void nav_countdown(gui_ctrl_t *c) { app_countdown_create(); gui_switch_page(3); }
static void nav_alarm(gui_ctrl_t *c)    { app_alarm_create();     gui_switch_page(4); }
static void nav_settings(gui_ctrl_t *c) { app_settings_create();  gui_switch_page(5); }
static void nav_debug(gui_ctrl_t *c)    { touch_debug_create();   gui_switch_page(10); }

/* ==================================================================
 * watch_tick_1s — 每秒更新时间和日期
 * ================================================================== */
static void watch_tick_1s(gui_page_t *page)
{
    rtc_time_t time;
    rtc_date_t date;
    rtc_get_time(&time);
    rtc_get_date(&date);

    watch_ctrls[1].time.hh = time.hour;
    watch_ctrls[1].time.mm = time.minute;
    watch_ctrls[1].time.ss = time.second;

    sprintf(watch_ctrls[2].label, "%s, %04d/%02d/%02d",
            week_str[date.weekday], date.year, date.month, date.date);
    sprintf(watch_ctrls[0].label, "%s  %02d%%",
            week_str[date.weekday], 80);

    /* 状态栏: 深蓝背景 */
    extern uint32_t g_back_color;
    g_back_color = GUI_BG_COLOR;
    watch_ctrls[0].draw(&watch_ctrls[0]);

    /* 时间日期: 白卡片背景 */
    uint16_t saved = page->bg_color;
    page->bg_color = GUI_CARD_BG;
    watch_ctrls[1].draw(&watch_ctrls[1]);
    watch_ctrls[2].draw(&watch_ctrls[2]);
    page->bg_color = saved;
}

/* ==================================================================
 * watch_on_touch — 滑动检测 + 卡片按钮 + 齿轮按钮
 * ================================================================== */
static void watch_on_touch(gui_page_t *page, gui_event_t ev, uint16_t x, uint16_t y)
{
    static uint16_t down_x = 0, down_y = 0;

    if (ev == GUI_EVENT_TOUCH_DOWN) {
        down_x = x; down_y = y;
        swipe_active = 1;
        swipe_start_x = x; swipe_start_y = y;
        return;
    }

    if (ev == GUI_EVENT_TOUCH_UP) {
        if (!swipe_active) return;
        swipe_active = 0;

        int16_t dx = (int16_t)x - (int16_t)down_x;
        int16_t dy = (int16_t)y - (int16_t)down_y;

        /* 滑动 >30px → 切页 */
        if (dx > 20 && (dy < 30 && dy > -30)) {
            app_countdown_create(); gui_switch_page(3); return;
        }
        if (dx < -20 && (dy < 30 && dy > -30)) {
            app_stopwatch_create(); gui_switch_page(2); return;
        }

        /* 点击检测 (移动 < 15px) */
        if (dx < 15 && dx > -15 && dy < 15 && dy > -15) {
            /* 齿轮按钮 (右上 218,2 ~ 242,22) */
            if (x >= 218 && x < 242 && y >= 2 && y < 22) {
                app_settings_create(); gui_switch_page(5); return;
            }
            /* Debug (左上 2,2 ~ 18,18) */
            if (x >= 2 && x < 18 && y >= 2 && y < 18) {
                touch_debug_create(); gui_switch_page(10); return;
            }
            /* 秒表卡片 (8,175 ~ 80,235) */
            if (x >= 8 && x < 80 && y >= 175 && y < 235) {
                app_stopwatch_create(); gui_switch_page(2); return;
            }
            /* 倒计时卡片 (84,175 ~ 156,235) */
            if (x >= 84 && x < 156 && y >= 175 && y < 235) {
                app_countdown_create(); gui_switch_page(3); return;
            }
            /* 闹钟卡片 (160,175 ~ 232,235) */
            if (x >= 160 && x < 232 && y >= 175 && y < 235) {
                app_alarm_create(); gui_switch_page(4); return;
            }
        }
    }
}

/* ==================================================================
 * watch_render — 自定义渲染 (背景卡片 + 图标)
 * ================================================================== */
static void watch_render(gui_page_t *page)
{
    if (!page->needs_redraw) return;

    extern uint32_t g_back_color;
    g_back_color = GUI_BG_COLOR;
    lcd_clear(GUI_BG_COLOR);

    /* 状态栏 */
    draw_battery(3, 4, 80, GUI_TEXT_SUB);
    lcd_show_string(20, 2, 150, 18, 12, "", GUI_TEXT_SUB);  /* 由tick刷新 */
    watch_ctrls[0].draw(&watch_ctrls[0]);

    /* 齿轮按钮 (右上) */
    draw_gear(228, 10, 7, GUI_TEXT_SUB);

    /* 白色卡片背景 (含时间日期区域) */
    gui_draw_rounded_rect(10, 28, 220, 110, 10, GUI_CARD_BG, 1);

    /* 时间日期 (白卡片上) */
    uint16_t saved_bg = page->bg_color;
    page->bg_color = GUI_CARD_BG;
    watch_ctrls[1].draw(&watch_ctrls[1]);
    watch_ctrls[2].draw(&watch_ctrls[2]);
    page->bg_color = saved_bg;

    /* 页指示点 (3页: 秒表/表盘/倒计时, 当前=表盘index1) */
    draw_page_dots(152, 3, 1);

    /* 快捷卡片: 秒表 / 倒计时 / 闹钟 */
    gui_draw_rounded_rect(8,  175, 72, 60, 8, GUI_CARD_BG, 1);
    gui_draw_rounded_rect(84, 175, 72, 60, 8, GUI_CARD_BG, 1);
    gui_draw_rounded_rect(160, 175, 72, 60, 8, GUI_CARD_BG, 1);

    /* 卡片图标 */
    draw_stopwatch_icon(44,  197, 10, GUI_ACCENT);
    draw_hourglass_icon(120, 197, 8, GUI_ACCENT);
    draw_bell_icon(196, 197, 8, GUI_ACCENT);

    /* 卡片文字 */
    uint32_t saved = g_back_color;
    g_back_color = GUI_CARD_BG;
    lcd_show_string(16,  210, 80,  230, 12, "StopW", GUI_TEXT_MAIN);
    lcd_show_string(92,  210, 156, 230, 12, "CountD", GUI_TEXT_MAIN);
    lcd_show_string(170, 210, 232, 230, 12, "Alarm",  GUI_TEXT_MAIN);
    g_back_color = saved;

    page->needs_redraw = 0;
}

/* ==================================================================
 * app_watch_create
 * ================================================================== */
static uint8_t watch_created = 0;
void app_watch_create(void)
{
    if (watch_created) return;
    watch_created = 1;
    gui_ctrl_t *c = watch_ctrls;

    /* 0: 状态栏文字 */
    gui_ctrl_init_label(&c[0], 25, 2, "Mon  80%", 12, GUI_TEXT_SUB);

    /* 1: 大时间 HH:MM:SS (白色卡片上) */
    gui_ctrl_init_time(&c[1], 0, 42, 32, GUI_TEXT_MAIN);

    /* 2: 日期+星期 (白色卡片上) */
    gui_ctrl_init_label(&c[2], 0, 86, "Monday, June 06", 16, GUI_TEXT_SUB);
    c[2].x = (240 - 16 * 8) / 2;

    /* 3-4: 占位 */
    gui_ctrl_init_label(&c[3], 0, 0, "", 0, 0);
    gui_ctrl_init_label(&c[4], 0, 0, "", 0, 0);

    watch_page.page_id       = PAGE_WATCH;
    watch_page.controls      = watch_ctrls;
    watch_page.ctrl_count    = WATCH_CTRLS;
    watch_page.bg_color      = GUI_BG_COLOR;
    watch_page.on_tick_1s    = watch_tick_1s;
    watch_page.on_render     = watch_render;
    watch_page.on_touch      = watch_on_touch;

    gui_register_page(&watch_page);
}
