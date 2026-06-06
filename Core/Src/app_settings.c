/**
 * @file app_settings.c
 * @brief 设置菜单 — 卡片列表入口 (Time&Date / Display / Calibrate / About)
 */

#include "app_settings.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include "app_calibrate.h"
#include <string.h>

#define PAGE_SETTINGS   5

static gui_page_t sm_page;
static gui_ctrl_t sm_ctrls[6];

/* 子页面外部声明 */
extern void app_timedate_create(void);
extern void app_display_create(void);

static void sm_timedate(gui_ctrl_t *c)  { app_timedate_create();  gui_switch_page(51); }
static void sm_display(gui_ctrl_t *c)   { app_display_create();   gui_switch_page(52); }
static void sm_calibrate(gui_ctrl_t *c) { app_calibrate_create(); gui_switch_page(6); }
static void sm_back(gui_ctrl_t *c)      { gui_switch_page(1); }

static uint8_t sm_created = 0;
void app_settings_create(void)
{
    if (sm_created) return;
    sm_created = 1;
    gui_ctrl_t *c = sm_ctrls;

    gui_ctrl_init_label(&c[0], 5, 5, "SETTINGS", 16, GUI_TEXT_MAIN);

    /* 菜单卡片 (白底, 深灰字) */
    gui_ctrl_init_button(&c[1], 10, 30,  220, 42, "Time & Date", 16, sm_timedate);
    c[1].bg_color = GUI_CARD_BG; c[1].fg_color = GUI_TEXT_MAIN;

    gui_ctrl_init_button(&c[2], 10, 78,  220, 42, "Display", 16, sm_display);
    c[2].bg_color = GUI_CARD_BG; c[2].fg_color = GUI_TEXT_MAIN;

    gui_ctrl_init_button(&c[3], 10, 126, 220, 42, "Calibrate", 16, sm_calibrate);
    c[3].bg_color = GUI_CARD_BG; c[3].fg_color = GUI_TEXT_MAIN;

    gui_ctrl_init_button(&c[4], 10, 174, 220, 42, "About", 16, NULL);
    c[4].bg_color = GUI_CARD_BG; c[4].fg_color = GUI_TEXT_MAIN;

    gui_ctrl_init_button(&c[5], 80, 250, 80, 34, "Back", 16, sm_back);

    sm_page.page_id    = PAGE_SETTINGS;
    sm_page.controls   = sm_ctrls;
    sm_page.ctrl_count = 6;
    sm_page.bg_color   = GUI_BG_COLOR;

    gui_register_page(&sm_page);
}
