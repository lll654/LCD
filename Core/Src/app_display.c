/**
 * @file app_display.c
 * @brief Display 设置子页 (page 52) — 格式 + 亮度
 */

#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include "../../Drivers/BSP/GUI/gui.h"
#include <stdio.h>
#include <string.h>

static gui_page_t dp_page;
static gui_ctrl_t dp_ctrls[9];

static void toggle_fmt(gui_ctrl_t *c) {
    gui.hour_format = !gui.hour_format;
    strcpy(c->label, gui.hour_format ? "12H" : "24H");
    c->draw(c); beep_set(BEEP_SHORT);
}
static void br_inc(gui_ctrl_t *c) {
    if (gui.brightness < 100) gui.brightness += 10;
    sprintf(dp_ctrls[4].label, "%d%%", gui.brightness);
    dp_ctrls[4].draw(&dp_ctrls[4]);
    LCD_BL(gui.brightness > 0 ? 1 : 0);
    beep_set(BEEP_SHORT);
}
static void br_dec(gui_ctrl_t *c) {
    if (gui.brightness > 10) gui.brightness -= 10;
    sprintf(dp_ctrls[4].label, "%d%%", gui.brightness);
    dp_ctrls[4].draw(&dp_ctrls[4]);
    LCD_BL(gui.brightness > 0 ? 1 : 0);
    beep_set(BEEP_SHORT);
}
static void back(gui_ctrl_t *c) { gui_switch_page(5); }

static uint8_t created = 0;
void app_display_create(void)
{
    if (created) return; created = 1;
    gui_ctrl_t *c = dp_ctrls;

    gui_ctrl_init_label(&c[0], 5, 5, "DISPLAY", 16, GUI_TEXT_MAIN);

    /* 分割线 */
    gui_ctrl_init_rect(&c[1], 5, 28, 230, 2, GUI_LINE_COLOR);

    /* 格式 */
    gui_ctrl_init_label(&c[2], 10, 45, "Hour Format:", 16, GUI_TEXT_SUB);
    gui_ctrl_init_button(&c[3], 150, 40, 70, 30,
                         gui.hour_format ? "12H" : "24H", 16, toggle_fmt);

    /* 亮度 */
    gui_ctrl_init_label(&c[5], 10, 90, "Brightness:", 16, GUI_TEXT_SUB);
    gui_ctrl_init_label(&c[4], 135, 90, "80%", 16, GUI_TEXT_MAIN);
    sprintf(c[4].label, "%d%%", gui.brightness);
    gui_ctrl_init_button(&c[6], 105, 86, 26, 26, "-", 12, br_dec);
    gui_ctrl_init_button(&c[7], 165, 86, 26, 26, "+", 12, br_inc);

    /* Back */
    gui_ctrl_init_button(&c[8], 80, 200, 80, 34, "Back", 16, back);

    dp_page.page_id = 52; dp_page.controls = dp_ctrls; dp_page.ctrl_count = 9;
    dp_page.bg_color = GUI_BG_COLOR;
    gui_register_page(&dp_page);
}
