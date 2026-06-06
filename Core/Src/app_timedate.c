/**
 * @file app_timedate.c
 * @brief Time & Date 设置子页 (page 51)
 */

#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/RTC/rtc.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include "../../Drivers/BSP/GUI/gui.h"
#include <stdio.h>
#include <string.h>

static gui_page_t td_page;
static gui_ctrl_t td_ctrls[18];

static uint8_t  h = 12, m = 0, s = 0;
static uint16_t y = 2026;
static uint8_t  mo = 6, d = 6, w = 5;

static const char *ws[] = {"","Mon","Tue","Wed","Thu","Fri","Sat","Sun"};

static void upd_t(void) { sprintf(td_ctrls[0].label,"%02d:%02d:%02d",h,m,s); td_ctrls[0].draw(&td_ctrls[0]); }
static void upd_d(void) {
    sprintf(td_ctrls[8].label,"%04d-%02d-%02d",(int)y,mo,d); td_ctrls[8].draw(&td_ctrls[8]);
    rtc_get_weekday(y,mo,d,&w);
    sprintf(td_ctrls[9].label,"%s",ws[w]); td_ctrls[9].draw(&td_ctrls[9]);
}

static void h_i(gui_ctrl_t *c) { h=(h+1)%24; upd_t(); }  static void h_d(gui_ctrl_t *c) { h=(h+23)%24; upd_t(); }
static void m_i(gui_ctrl_t *c) { m=(m+1)%60; upd_t(); }  static void m_d(gui_ctrl_t *c) { m=(m+59)%60; upd_t(); }
static void s_i(gui_ctrl_t *c) { s=(s+1)%60; upd_t(); }  static void s_d(gui_ctrl_t *c) { s=(s+59)%60; upd_t(); }
static void y_i(gui_ctrl_t *c) { if(y<2099)y++; upd_d(); } static void y_d(gui_ctrl_t *c) { if(y>2000)y--; upd_d(); }
static void mo_i(gui_ctrl_t *c){ mo=(mo%12)+1; upd_d(); } static void mo_d(gui_ctrl_t *c){ mo=(mo+10)%12+1; upd_d(); }
static void d_i(gui_ctrl_t *c) { d=(d%31)+1; upd_d(); }   static void d_d(gui_ctrl_t *c) { d=(d+29)%31+1; upd_d(); }

static void save_t(gui_ctrl_t *c) { rtc_set_time(h,m,s); beep_set(BEEP_LONG); }
static void save_d(gui_ctrl_t *c) { rtc_set_date(y,mo,d); beep_set(BEEP_LONG); }
static void back(gui_ctrl_t *c)   { gui_switch_page(5); }

static uint8_t created = 0;
void app_timedate_create(void)
{
    if (created) return; created = 1;
    gui_ctrl_t *c = td_ctrls;
    rtc_time_t t; rtc_date_t dt;
    rtc_get_time(&t); rtc_get_date(&dt);
    h=t.hour; m=t.minute; s=t.second;
    y=dt.year; mo=dt.month; d=dt.date; w=dt.weekday;

    /* Time display */
    gui_ctrl_init_label(&c[0], 0, 5, "12:00:00", 24, GUI_TEXT_MAIN);
    c[0].x = (240 - 8*12) / 2; upd_t();

    /* H +/- */
    gui_ctrl_init_button(&c[1], 12, 35, 26, 22, "+", 12, h_i);
    gui_ctrl_init_button(&c[2], 12, 58, 26, 22, "-", 12, h_d);
    /* M +/- */
    gui_ctrl_init_button(&c[3], 72, 35, 26, 22, "+", 12, m_i);
    gui_ctrl_init_button(&c[4], 72, 58, 26, 22, "-", 12, m_d);
    /* S +/- */
    gui_ctrl_init_button(&c[5], 132, 35, 26, 22, "+", 12, s_i);
    gui_ctrl_init_button(&c[6], 132, 58, 26, 22, "-", 12, s_d);
    /* Save Time */
    gui_ctrl_init_button(&c[7], 175, 35, 55, 45, "Save", 12, save_t);

    /* Date display */
    gui_ctrl_init_label(&c[8],  0, 90, "2026-06-06", 16, GUI_TEXT_MAIN);
    c[8].x = (240 - 10*8) / 2;
    gui_ctrl_init_label(&c[9],  0, 110, "  Fri", 12, GUI_TEXT_SUB);
    c[9].x = (240 - 4*6) / 2; upd_d();

    /* Y +/- */
    gui_ctrl_init_button(&c[10], 12, 128, 26, 22, "+", 12, y_i);
    gui_ctrl_init_button(&c[11], 12, 151, 26, 22, "-", 12, y_d);
    /* M +/- */
    gui_ctrl_init_button(&c[12], 72, 128, 26, 22, "+", 12, mo_i);
    gui_ctrl_init_button(&c[13], 72, 151, 26, 22, "-", 12, mo_d);
    /* D +/- */
    gui_ctrl_init_button(&c[14], 132, 128, 26, 22, "+", 12, d_i);
    gui_ctrl_init_button(&c[15], 132, 151, 26, 22, "-", 12, d_d);
    /* Save Date */
    gui_ctrl_init_button(&c[16], 175, 128, 55, 45, "Save", 12, save_d);

    /* Back */
    gui_ctrl_init_button(&c[17], 80, 260, 80, 34, "Back", 16, back);

    td_page.page_id = 51; td_page.controls = td_ctrls; td_page.ctrl_count = 18;
    td_page.bg_color = GUI_BG_COLOR;
    gui_register_page(&td_page);
}
