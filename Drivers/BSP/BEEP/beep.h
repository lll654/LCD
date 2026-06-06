/**
 * @file beep.h
 * @brief 蜂鸣器驱动接口 — PA8 GPIO控制有源蜂鸣器
 */

#ifndef __BEEP_H
#define __BEEP_H

#include "../../SYSTEM/sys/sys.h"

/* 引脚: PA8 — 有源蜂鸣器 (高电平=响) */
#define BEEP_GPIO_PORT          GPIOA
#define BEEP_GPIO_PIN           GPIO_PIN_8
#define BEEP_GPIO_CLK_ENABLE()  do { __HAL_RCC_GPIOA_CLK_ENABLE(); } while (0)
#define BEEP(x)                 do { (x) ? \
                                    HAL_GPIO_WritePin(BEEP_GPIO_PORT, BEEP_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(BEEP_GPIO_PORT, BEEP_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)

/* 蜂鸣模式枚举 */
typedef enum
{
    BEEP_OFF     = 0,   /* 关闭 */
    BEEP_SHORT   = 1,   /* 短响 50ms  — 按钮反馈 */
    BEEP_LONG    = 2,   /* 长响 200ms — 操作确认 */
    BEEP_DOUBLE  = 3,   /* 双短响     — 特殊提示 */
    BEEP_ALARM   = 4,   /* 循环报警   — 闹钟/倒计时到时, 200ms响/200ms停交替 */
} beep_mode_t;

/**
 * @brief  初始化蜂鸣器GPIO
 * 功能: 配置PA8为推挽输出, 初始拉低(关闭)
 */
void beep_init(void);

/**
 * @brief  设置蜂鸣模式 (立即生效, 覆盖当前模式)
 * 输入: mode — 蜂鸣模式枚举值
 */
void beep_set(beep_mode_t mode);

/**
 * @brief  蜂鸣器状态机驱动
 * 功能: 按当前模式切换GPIO电平, 实现短响/长响/双响/循环报警
 * 调用: 应在main循环中以~10ms间隔周期调用
 */
void beep_tick(void);

#endif
