
#include "gui.h"
#include "../../BSP/LCD/lcd.h"
#include "../../BSP/TOUCH/touch.h"
#include "../../BSP/RTC/rtc.h"
#include "../../SYSTEM/delay/delay.h"
#include <string.h>
#include <stdio.h>

/* GUI全局实例 */
gui_state_t gui = {0};

/* 页面注册表 (最多10个页面) */
static gui_page_t *gui_pages[10] = {0};
static uint8_t     gui_page_count = 0;

/* 上一个触摸的控件 (用于按钮释放检测) */
static gui_ctrl_t *last_touch_ctrl = NULL;

/* ========================== 绘图辅助 ========================== */

/**
 * @brief   绘制圆角矩形 (实心或空心)
 * @param   x, y    : 左上角
 * @param   w, h    : 宽高
 * @param   radius  : 圆角半径
 * @param   color   : 颜色
 * @param   filled  : 1=实心, 0=空心
 * @retval  无
 */
/* 全局背景色引用 (在lcd.c中定义) */
extern uint32_t g_back_color;

void gui_draw_rounded_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           uint8_t radius, uint16_t color, uint8_t filled)
{
    uint16_t ex = x + w - 1;
    uint16_t ey = y + h - 1;
    uint8_t r = radius;

    if (w < (r * 2) || h < (r * 2)) r = 0;

    if (filled)
    {
        /* 实心: 中间矩形 + 四个角的扇形 */
        lcd_fill(x + r, y, ex - r, ey, color);          /* 中间横条 */
        if (r > 0)
        {
            lcd_fill(x, y + r, ex, ey - r, color);      /* 中间竖条 */
            lcd_fill_circle(x + r, y + r, r, color);    /* 左上 */
            lcd_fill_circle(ex - r, y + r, r, color);   /* 右上 */
            lcd_fill_circle(x + r, ey - r, r, color);   /* 左下 */
            lcd_fill_circle(ex - r, ey - r, r, color);  /* 右下 */
        }
    }
    else
    {
        /* 空心: 四条边 + 四个角的弧线 */
        lcd_draw_line(x + r, y, ex - r, y, color);      /* 上边 */
        lcd_draw_line(x + r, ey, ex - r, ey, color);    /* 下边 */
        lcd_draw_line(x, y + r, x, ey - r, color);      /* 左边 */
        lcd_draw_line(ex, y + r, ex, ey - r, color);    /* 右边 */
        if (r > 0)
        {
            lcd_draw_circle(x + r, y + r, r, color);    /* 左上弧 */
            lcd_draw_circle(ex - r, y + r, r, color);   /* 右上弧 */
            lcd_draw_circle(x + r, ey - r, r, color);   /* 左下弧 */
            lcd_draw_circle(ex - r, ey - r, r, color);  /* 右下弧 */
        }
    }
}

/**
 * @brief   在矩形区域内居中绘制文字
 * @param   x, y, w, h : 矩形区域
 * @param   text       : 文字内容
 * @param   font_size  : 字号
 * @param   color      : 颜色
 * @retval  无
 */
void gui_draw_centered_text(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                            const char *text, uint8_t font_size, uint16_t color, uint16_t bg)
{
    uint16_t char_w = font_size >> 1;   /* ASCII字宽 = 字号/2 */
    uint16_t len = strlen(text);
    uint16_t text_w = len * char_w;
    uint16_t text_h = font_size;
    uint16_t tx, ty;
    uint32_t saved_bg = g_back_color;

    tx = x + (w - text_w) / 2;
    ty = y + (h - text_h) / 2;

    g_back_color = bg;
    lcd_show_string(tx, ty, tx + text_w, ty + text_h, font_size, (char *)text, color);
    g_back_color = saved_bg;            /* 恢复 */
}

/* ========================== 控件实现 ========================== */

/**
 * @brief   按钮命中测试
 */
static uint8_t btn_hit_test(gui_ctrl_t *ctrl, uint16_t tx, uint16_t ty)
{
    if (!ctrl->visible) return 0;
    return (tx >= ctrl->x && tx < ctrl->x + ctrl->w &&
            ty >= ctrl->y && ty < ctrl->y + ctrl->h);
}

/**
 * @brief   按钮事件处理
 */
static void btn_on_event(gui_ctrl_t *ctrl, gui_event_t ev, uint16_t tx, uint16_t ty)
{
    switch (ev)
    {
        case GUI_EVENT_TOUCH_DOWN:
            ctrl->btn.pressed = 1;
            ctrl->bg_color = GUI_BTN_PRESSED;
            if (ctrl->draw) ctrl->draw(ctrl);
            break;

        case GUI_EVENT_TOUCH_UP:
            if (ctrl->btn.pressed)
                ctrl->btn.pressed = 0;
            ctrl->bg_color = GUI_BTN_BG;
            if (ctrl->draw) ctrl->draw(ctrl);
            break;

        case GUI_EVENT_BUTTON_CLICK:
            if (ctrl->btn.on_click)
                ctrl->btn.on_click(ctrl);
            break;

        default:
            break;
    }
}

/**
 * @brief   按钮绘制
 */
static void btn_draw(gui_ctrl_t *ctrl)
{
    if (!ctrl->visible) return;

    gui_draw_rounded_rect(ctrl->x, ctrl->y, ctrl->w, ctrl->h, 5, ctrl->bg_color, 1);
    gui_draw_rounded_rect(ctrl->x, ctrl->y, ctrl->w, ctrl->h, 5, GUI_BTN_BORDER, 0);
    gui_draw_centered_text(ctrl->x, ctrl->y, ctrl->w, ctrl->h,
                           ctrl->label, ctrl->font_size, ctrl->fg_color, ctrl->bg_color);
}

/**
 * @brief   标签命中测试
 */
static uint8_t lbl_hit_test(gui_ctrl_t *ctrl, uint16_t tx, uint16_t ty)
{
    return 0;   /* 标签不响应触摸 */
}

/**
 * @brief   标签绘制
 */
static void lbl_draw(gui_ctrl_t *ctrl)
{
    uint32_t saved_bg;
    if (!ctrl->visible) return;
    saved_bg = g_back_color;
    g_back_color = (gui.current_page) ? gui.current_page->bg_color : GUI_BG_COLOR;
    lcd_show_string(ctrl->x, ctrl->y, ctrl->x + ctrl->w, ctrl->y + ctrl->h,
                    ctrl->font_size, ctrl->label, ctrl->fg_color);
    g_back_color = saved_bg;
}

/**
 * @brief   时间控件绘制 (HH:MM:SS 大字体)
 */
static void time_draw(gui_ctrl_t *ctrl)
{
    char buf[9];
    if (!ctrl->visible) return;

    if (gui.hour_format == 1 && ctrl->time.hh > 12)
        ctrl->time.hh -= 12;
    if (gui.hour_format == 1 && ctrl->time.hh == 0)
        ctrl->time.hh = 12;

    sprintf(buf, "%02d:%02d:%02d", ctrl->time.hh, ctrl->time.mm, ctrl->time.ss);
    gui_draw_centered_text(ctrl->x, ctrl->y, ctrl->w, ctrl->h,
                           buf, ctrl->font_size, ctrl->fg_color, gui.current_page->bg_color);
}

/**
 * @brief   矩形控件绘制
 */
static void rect_draw(gui_ctrl_t *ctrl)
{
    if (!ctrl->visible) return;
    lcd_fill(ctrl->x, ctrl->y, ctrl->x + ctrl->w - 1, ctrl->y + ctrl->h - 1, ctrl->bg_color);
}

/* ========================== 控件工厂 ========================== */

void gui_ctrl_init_button(gui_ctrl_t *c, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                          const char *text, uint8_t font_size,
                          void (*on_click)(gui_ctrl_t *c))
{
    memset(c, 0, sizeof(gui_ctrl_t));
    c->type      = GUI_CTRL_BUTTON;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->visible   = 1;
    c->bg_color  = GUI_BTN_BG;
    c->fg_color  = GUI_BTN_TEXT;
    c->font_size = font_size;
    strncpy(c->label, text, 19);
    c->btn.on_click = on_click;
    c->draw      = btn_draw;
    c->hit_test  = btn_hit_test;
    c->on_event  = btn_on_event;
}

void gui_ctrl_init_label(gui_ctrl_t *c, uint16_t x, uint16_t y,
                         const char *text, uint8_t font_size, uint16_t color)
{
    memset(c, 0, sizeof(gui_ctrl_t));
    c->type      = GUI_CTRL_LABEL;
    c->x = x; c->y = y;
    c->w = 240; c->h = font_size;
    c->visible   = 1;
    c->fg_color  = color;
    c->font_size = font_size;
    strncpy(c->label, text, 19);
    c->draw      = lbl_draw;
    c->hit_test  = lbl_hit_test;
}

void gui_ctrl_init_time(gui_ctrl_t *c, uint16_t x, uint16_t y,
                        uint8_t font_size, uint16_t color)
{
    memset(c, 0, sizeof(gui_ctrl_t));
    c->type      = GUI_CTRL_TIME;
    c->x = x; c->y = y;
    c->w = 240; c->h = font_size + 8;
    c->visible   = 1;
    c->fg_color  = color;
    c->font_size = font_size;
    c->draw      = time_draw;
    c->hit_test  = lbl_hit_test;
}

void gui_ctrl_init_rect(gui_ctrl_t *c, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    memset(c, 0, sizeof(gui_ctrl_t));
    c->type      = GUI_CTRL_RECT;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->visible   = 1;
    c->bg_color  = color;
    c->draw      = rect_draw;
    c->hit_test  = lbl_hit_test;
}

/* ========================== GUI核心 ========================== */

/**
 * @brief   初始化GUI
 */
void gui_init(void)
{
    memset(&gui, 0, sizeof(gui_state_t));
    gui.brightness  = 80;
    gui.hour_format = 0;                /* 24小时制 */
    gui.last_tick_1s = HAL_GetTick();
    gui.last_tick_100ms = HAL_GetTick();
}

/**
 * @brief   注册页面
 */
void gui_register_page(gui_page_t *page)
{
    if (gui_page_count < 10)
        gui_pages[gui_page_count++] = page;
}

/**
 * @brief   切换到指定页面
 */
void gui_switch_page(uint8_t page_id)
{
    gui_page_t *new_page = NULL;

    for (uint8_t i = 0; i < gui_page_count; i++)
    {
        if (gui_pages[i] && gui_pages[i]->page_id == page_id)
        {
            new_page = gui_pages[i];
            break;
        }
    }
    if (!new_page) return;

    /* 保存到页面栈 */
    if (gui.current_page && gui.stack_depth < 8)
    {
        gui.page_stack[gui.stack_depth++] = gui.current_page;
    }

    /* 退出旧页 */
    if (gui.current_page && gui.current_page->on_exit)
        gui.current_page->on_exit(gui.current_page);

    /* 进入新页 */
    gui.current_page = new_page;
    gui.current_page->needs_redraw = 1;
    if (new_page->on_enter)
        new_page->on_enter(new_page);

    last_touch_ctrl = NULL;
}

/**
 * @brief   返回上一页
 */
void gui_go_back(void)
{
    if (gui.stack_depth == 0) return;

    if (gui.current_page && gui.current_page->on_exit)
        gui.current_page->on_exit(gui.current_page);

    gui.current_page = gui.page_stack[--gui.stack_depth];
    gui.current_page->needs_redraw = 1;
    if (gui.current_page->on_enter)
        gui.current_page->on_enter(gui.current_page);

    last_touch_ctrl = NULL;
}

/**
 * @brief   渲染当前页面
 */
void gui_render(void)
{
    gui_page_t *p = gui.current_page;
    if (!p) return;

    /* 自定义渲染 (校准页面等) */
    if (p->on_render)
    {
        p->on_render(p);
        return;
    }

    if (p->needs_redraw)
    {
        lcd_clear(p->bg_color);
        p->needs_redraw = 0;
    }

    /* 绘制所有可见控件 */
    for (uint8_t i = 0; i < p->ctrl_count; i++)
    {
        gui_ctrl_t *c = &p->controls[i];
        if (c->visible && c->draw)
            c->draw(c);
    }
}

/**
 * @brief   分发触摸事件
 */
void gui_dispatch_touch(gui_event_t ev, uint16_t x, uint16_t y)
{
    gui_page_t *p = gui.current_page;
    if (!p) return;

    /* 控件命中测试 (逆序: 顶层控件优先) */
    gui_ctrl_t *hit_ctrl = NULL;
    for (int8_t i = p->ctrl_count - 1; i >= 0; i--)
    {
        gui_ctrl_t *c = &p->controls[i];
        if (c->hit_test && c->hit_test(c, x, y))
        {
            hit_ctrl = c;
            break;
        }
    }

    /* 处理点击事件: 按钮按下+释放 = 点击 */
    if (ev == GUI_EVENT_TOUCH_DOWN && hit_ctrl && hit_ctrl->type == GUI_CTRL_BUTTON)
    {
        last_touch_ctrl = hit_ctrl;
        if (hit_ctrl->on_event)
            hit_ctrl->on_event(hit_ctrl, ev, x, y);
    }
    else if (ev == GUI_EVENT_TOUCH_UP)
    {
        if (last_touch_ctrl && last_touch_ctrl == hit_ctrl &&
            last_touch_ctrl->type == GUI_CTRL_BUTTON)
        {
            /* 按钮点击! */
            if (last_touch_ctrl->on_event)
                last_touch_ctrl->on_event(last_touch_ctrl, GUI_EVENT_BUTTON_CLICK, x, y);
        }
        if (last_touch_ctrl && last_touch_ctrl->on_event)
            last_touch_ctrl->on_event(last_touch_ctrl, ev, x, y);
        last_touch_ctrl = NULL;
    }
    else if (hit_ctrl && hit_ctrl->on_event)
    {
        hit_ctrl->on_event(hit_ctrl, ev, x, y);
    }

    /* 页面级触摸回调 */
    if (p->on_touch)
        p->on_touch(p, ev, x, y);
}

/**
 * @brief   1秒滴答
 */
void gui_tick_1s(void)
{
    uint32_t now = HAL_GetTick();
    if (now - gui.last_tick_1s >= 1000)
    {
        gui.last_tick_1s = now;
        if (gui.current_page && gui.current_page->on_tick_1s)
            gui.current_page->on_tick_1s(gui.current_page);
    }
}

/**
 * @brief   100ms滴答
 */
void gui_tick_100ms(void)
{
    uint32_t now = HAL_GetTick();
    if (now - gui.last_tick_100ms >= 100)
    {
        gui.last_tick_100ms = now;
        if (gui.current_page && gui.current_page->on_tick_100ms)
            gui.current_page->on_tick_100ms(gui.current_page);
    }
}
