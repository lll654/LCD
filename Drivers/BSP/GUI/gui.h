/**
 ****************************************************************************************************
 * @file        gui.h
 * @brief       GUI框架头文件 — 页面管理 / 控件 / 触摸事件
 *
 *  架构:
 *    gui_page_t  页面描述符 (控件数组 + 回调)
 *    gui_ctrl_t  控件 (按钮/标签/时间/矩形)
 *    gui_state_t 全局状态 (当前页/页面栈/设置)
 *
 *  生命周期:
 *    gui_init() → gui_register_page() → gui_switch_page()
 *    main loop: touch_scan() → gui_dispatch_touch() → gui_render()
 ****************************************************************************************************
 */

#ifndef __GUI_H
#define __GUI_H

#include "../../SYSTEM/sys/sys.h"

/* ========================== 颜色主题 (蓝白卡片风) ========================== */
#define GUI_BG_COLOR            0x1B5B  /* 深蓝背景 #1A3A5C → 565≈0x1B5B */
#define GUI_CARD_BG             0xFFFF  /* 卡片/按钮白底 */
#define GUI_ACCENT              0x34BF  /* 亮蓝强调 #2196F3 → 565≈0x34BF */
#define GUI_TITLE_TEXT          0xFFFF  /* 标题栏白色文字 */
#define GUI_BTN_BG              0x3DEF  /* 按钮浅蓝灰 */
#define GUI_BTN_PRESSED         0x34BF  /* 按钮按下=亮蓝 */
#define GUI_BTN_BORDER          0xAD55  /* 按钮浅灰边框 */
#define GUI_BTN_TEXT            0xFFFF  /* 按钮白色文字 */
#define GUI_TEXT_MAIN           0x2104  /* 主文字深灰 */
#define GUI_TEXT_SUB            0x8410  /* 副文字中灰 */
#define GUI_TIME_COLOR          0x2104  /* 时间文字=深灰 (白卡片上) */
#define GUI_DATE_COLOR          0x8410  /* 日期文字=中灰 */
#define GUI_LINE_COLOR          0xCE79  /* 浅灰分割线 */
#define GUI_NAV_DOT             0x8410  /* 未选中页点 */
#define GUI_NAV_DOT_ACTIVE      0x34BF  /* 当前页点亮蓝 */

/* ========================== 事件类型 ========================== */
typedef enum
{
    GUI_EVENT_NONE          = 0,
    GUI_EVENT_TOUCH_DOWN,               /* 触摸按下 */
    GUI_EVENT_TOUCH_UP,                 /* 触摸释放 */
    GUI_EVENT_TOUCH_HOLD,               /* 触摸按住 (持续按压) */
    GUI_EVENT_BUTTON_CLICK,             /* 按钮点击 (按下+同位置释放) */
    GUI_EVENT_TICK_1S,                  /* 1秒时钟滴答 */
    GUI_EVENT_TICK_100MS,               /* 100ms滴答 */
    GUI_EVENT_ALARM,                    /* 闹钟触发 */
} gui_event_t;

/* ========================== 控件类型 ========================== */
typedef enum
{
    GUI_CTRL_NONE       = 0,
    GUI_CTRL_BUTTON,                    /* 按钮 — 圆角矩形 + 居中文字 + 点击回调 */
    GUI_CTRL_LABEL,                     /* 文本标签 — 静态文字, 不响应触摸 */
    GUI_CTRL_TIME,                      /* 时间显示 — HH:MM:SS 格式 */
    GUI_CTRL_RECT,                      /* 纯色矩形 — 分割线/背景块 */
} gui_ctrl_type_t;

struct gui_ctrl;
struct gui_page;

/**
 * @brief  控件结构体 — GUI最小交互单元
 * @field  type       控件类型 (按钮/标签/时间/矩形)
 * @field  x,y,w,h    位置和尺寸 (LCD像素坐标)
 * @field  visible    是否可见 (0=隐藏)
 * @field  label      文本内容 (最多19字符)
 * @field  bg_color   背景色 (16位RGB565)
 * @field  fg_color   前景色/文字色
 * @field  font_size  字号 (12/16/24/32)
 * @field  draw       绘制方法指针
 * @field  hit_test   命中测试指针 → 返回1=命中
 * @field  on_event   事件处理指针
 * @field  btn/lbl/time/rect  类型特化数据 (联合体)
 */
typedef struct gui_ctrl
{
    gui_ctrl_type_t type;
    uint16_t x, y;
    uint16_t w, h;
    uint8_t  visible;
    char     label[20];
    uint16_t bg_color;
    uint16_t fg_color;
    uint8_t  font_size;

#pragma anon_unions
    union
    {
        struct { uint8_t pressed; void (*on_click)(struct gui_ctrl *c); } btn;
        struct { uint8_t padding[4]; } lbl;
        struct { uint8_t hh, mm, ss; uint8_t colon_on; } time;
        struct { uint8_t padding2[4]; } rect;
    };
#pragma no_anon_unions

    void (*draw)(struct gui_ctrl *ctrl);
    uint8_t (*hit_test)(struct gui_ctrl *ctrl, uint16_t tx, uint16_t ty);
    void (*on_event)(struct gui_ctrl *ctrl, gui_event_t ev, uint16_t tx, uint16_t ty);
} gui_ctrl_t;

/**
 * @brief  页面描述符 — 一组控件 + 生命周期回调
 * @field  page_id       页面唯一ID (1=表盘, 2=秒表, 3=倒计时, 5=设置, 6=校准, 10=调试)
 * @field  controls      控件数组指针
 * @field  ctrl_count    控件数量
 * @field  needs_redraw  脏标记 (1=下一帧全页重绘)
 * @field  bg_color      页面背景色
 * @field  on_enter      进入页面回调 → 初始化状态
 * @field  on_exit       离开页面回调 → 清理资源
 * @field  on_render     自定义渲染回调 (NULL=使用默认控件渲染, 非NULL=跳过控件只用此回调)
 * @field  on_tick_1s    每秒回调 → 更新时钟/倒计时
 * @field  on_tick_100ms 每100ms回调 → 更新秒表
 * @field  on_touch      页面级触摸回调 → 自定义触摸处理
 */
typedef struct gui_page
{
    uint8_t     page_id;
    char        title[20];
    gui_ctrl_t *controls;
    uint8_t     ctrl_count;
    uint8_t     needs_redraw;
    uint16_t    bg_color;

    void (*on_enter)(struct gui_page *page);
    void (*on_exit)(struct gui_page *page);
    void (*on_render)(struct gui_page *page);
    void (*on_tick_1s)(struct gui_page *page);
    void (*on_tick_100ms)(struct gui_page *page);
    void (*on_touch)(struct gui_page *page, gui_event_t ev, uint16_t x, uint16_t y);
} gui_page_t;

/**
 * @brief  GUI全局状态
 * @field  current_page  当前显示的页面指针
 * @field  page_stack    返回栈 (最多8层)
 * @field  stack_depth   当前栈深度
 * @field  hour_format   时间格式 (0=24H, 1=12H)
 * @field  brightness    背光亮度 (0-100, 步进10, PB15仅支持开关)
 * @field  alarm_on      闹钟使能状态
 */
typedef struct
{
    gui_page_t *current_page;
    gui_page_t *page_stack[8];
    uint8_t     stack_depth;
    uint16_t    touch_x, touch_y;
    uint8_t     touch_valid;
    uint8_t     touch_pressed;
    uint8_t     hour_format;
    uint8_t     brightness;
    uint8_t     alarm_on;
    uint32_t    last_tick_1s;
    uint32_t    last_tick_100ms;
} gui_state_t;

extern gui_state_t gui;

/* ========================== GUI 页面管理 API ========================== */

/** @brief 初始化GUI框架, 清零全局状态, 设置默认亮度和24H格式 */
void gui_init(void);

/**
 * @brief  注册页面到全局页面表 (最多10个)
 * @param  page  页面描述符指针 (必须为静态/全局变量)
 */
void gui_register_page(gui_page_t *page);

/**
 * @brief  切换到指定页面 (自动保存当前页到返回栈)
 * @param  page_id  目标页面ID
 * @note   若返回栈满(8层), 不保存当前页
 */
void gui_switch_page(uint8_t page_id);

/** @brief  返回上一页 (从返回栈弹出) */
void gui_go_back(void);

/**
 * @brief  渲染当前页面
 * @note   优先调用on_render (自定义), 否则绘制所有可见控件
 *         首次渲染(needs_redraw=1)时先清屏
 */
void gui_render(void);

/**
 * @brief  分发触摸事件到当前页面的控件
 * @param  ev  事件类型 (DOWN/UP/HOLD/CLICK)
 * @param  x   屏幕X坐标
 * @param  y   屏幕Y坐标
 * @note   逆序遍历控件(后面的在上层), 命中后调用控件on_event
 *         DOWN+UP在同控件 = 触发BUTTON_CLICK
 */
void gui_dispatch_touch(gui_event_t ev, uint16_t x, uint16_t y);

/** @brief  每秒滴答 — 驱动页面on_tick_1s回调 */
void gui_tick_1s(void);

/** @brief  每100ms滴答 — 驱动页面on_tick_100ms回调 */
void gui_tick_100ms(void);

/* ========================== 控件工厂函数 ========================== */

/**
 * @brief  创建按钮控件
 * @param  c         控件指针
 * @param  x,y,w,h   位置和尺寸
 * @param  text      按钮文字 (最多19字符)
 * @param  font_size 字号
 * @param  on_click  点击回调函数
 */
void gui_ctrl_init_button(gui_ctrl_t *c, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                          const char *text, uint8_t font_size,
                          void (*on_click)(gui_ctrl_t *c));

/**
 * @brief  创建标签控件 (静态文字, 不响应触摸)
 * @param  c         控件指针
 * @param  x,y       左上角坐标
 * @param  text      文字内容
 * @param  font_size 字号
 * @param  color     文字颜色 (16位RGB565)
 */
void gui_ctrl_init_label(gui_ctrl_t *c, uint16_t x, uint16_t y,
                         const char *text, uint8_t font_size, uint16_t color);

/**
 * @brief  创建时间显示控件 (自动格式化为HH:MM:SS)
 * @param  c         控件指针
 * @param  x,y       左上角坐标
 * @param  font_size 字号
 * @param  color     文字颜色
 * @note   使用前设置 ctrl->time.hh/mm/ss, 调用 ctrl->draw 刷新
 */
void gui_ctrl_init_time(gui_ctrl_t *c, uint16_t x, uint16_t y, uint8_t font_size, uint16_t color);

/**
 * @brief  创建纯色矩形控件 (用于分割线/背景块)
 * @param  c         控件指针
 * @param  x,y,w,h   位置和尺寸
 * @param  color     填充颜色
 */
void gui_ctrl_init_rect(gui_ctrl_t *c, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/* ========================== 底层绘图辅助 ========================== */

/**
 * @brief  绘制圆角矩形 (实心/空心)
 * @param  x,y,w,h   区域
 * @param  radius    圆角半径 (0=直角)
 * @param  color     颜色
 * @param  filled    1=实心填充, 0=仅边框
 */
void gui_draw_rounded_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           uint8_t radius, uint16_t color, uint8_t filled);

/**
 * @brief  在矩形区域内居中绘制文字
 * @param  x,y,w,h   矩形区域
 * @param  text      文字内容
 * @param  font_size 字号
 * @param  color     文字颜色
 * @param  bg        背景色
 * @note   自动保存/恢复全局背景色 g_back_color
 */
void gui_draw_centered_text(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                            const char *text, uint8_t font_size, uint16_t color, uint16_t bg);

#endif
