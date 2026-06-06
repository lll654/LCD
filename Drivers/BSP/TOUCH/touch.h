/**
 * @file touch.h
 * @brief XPT2046电阻触摸驱动 — 软件SPI / 滤波 / 校准 / 坐标转换
 *
 * M144Z-M4引脚: T_CS=PC13, T_CLK=PB0, T_MOSI=PF11, T_MISO=PB2, T_PEN=PB1
 */

#ifndef __TOUCH_H
#define __TOUCH_H

#include "../../SYSTEM/sys/sys.h"

/* ============================================================
 * XPT2046 引脚定义 — 正点原子 M144Z-M4 标准映射
 * 来源: M144Z-M4最小系统板硬件参考手册 STM32F407版
 * T_CS=PC13, T_SCK=PB0, T_MOSI=PF11, T_MISO=PB2, T_PEN=PB1
 * ============================================================ */
#define T_CS_GPIO_PORT          GPIOC
#define T_CS_GPIO_PIN           GPIO_PIN_13
#define T_CS_GPIO_CLK_ENABLE()  do { __HAL_RCC_GPIOC_CLK_ENABLE(); } while (0)
#define T_CS(x)                 do { (x) ? \
                                    HAL_GPIO_WritePin(T_CS_GPIO_PORT, T_CS_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(T_CS_GPIO_PORT, T_CS_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)

#define T_CLK_GPIO_PORT         GPIOB
#define T_CLK_GPIO_PIN          GPIO_PIN_0
#define T_CLK_GPIO_CLK_ENABLE() do { __HAL_RCC_GPIOB_CLK_ENABLE(); } while (0)
#define T_CLK(x)                do { (x) ? \
                                    HAL_GPIO_WritePin(T_CLK_GPIO_PORT, T_CLK_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(T_CLK_GPIO_PORT, T_CLK_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)

#define T_MOSI_GPIO_PORT        GPIOF
#define T_MOSI_GPIO_PIN         GPIO_PIN_11
#define T_MOSI_GPIO_CLK_ENABLE() do { __HAL_RCC_GPIOF_CLK_ENABLE(); } while (0)
#define T_MOSI(x)               do { (x) ? \
                                    HAL_GPIO_WritePin(T_MOSI_GPIO_PORT, T_MOSI_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(T_MOSI_GPIO_PORT, T_MOSI_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)

#define T_MISO_GPIO_PORT        GPIOB
#define T_MISO_GPIO_PIN         GPIO_PIN_2
#define T_MISO_GPIO_CLK_ENABLE() do { __HAL_RCC_GPIOB_CLK_ENABLE(); } while (0)
#define T_MISO_READ()           (HAL_GPIO_ReadPin(T_MISO_GPIO_PORT, T_MISO_GPIO_PIN))

#define T_PEN_GPIO_PORT         GPIOB
#define T_PEN_GPIO_PIN          GPIO_PIN_1
#define T_PEN_GPIO_CLK_ENABLE() do { __HAL_RCC_GPIOB_CLK_ENABLE(); } while (0)
#define T_PEN_READ()            (HAL_GPIO_ReadPin(T_PEN_GPIO_PORT, T_PEN_GPIO_PIN))
#define T_PEN_IRQn              EXTI1_IRQn
#define T_PEN_IRQHandler        EXTI1_IRQHandler

/* 触摸滤波参数 */
#define TOUCH_FILTER_SAMPLES    4
#define TOUCH_JITTER_THRESHOLD  50

/* 触摸状态 */
#define TOUCH_STATE_RELEASED    0
#define TOUCH_STATE_PRESSED     1
#define TOUCH_STATE_HOLD        2

/* 触摸校准结构体 */
typedef struct
{
    float x_scale;
    float y_scale;
    int16_t x_offset;
    int16_t y_offset;
    uint16_t magic;                     /* 0x5054 = 已校准 */
} touch_cal_t;

/* 触摸坐标结构体 */
typedef struct
{
    uint16_t x;
    uint16_t y;
    uint8_t state;
    uint8_t valid;
} touch_data_t;

extern touch_cal_t g_touch_cal;
extern touch_data_t g_touch_data;

void touch_init(void);
void touch_scan(void);
uint8_t touch_read_xy(uint16_t *x, uint16_t *y);
void touch_set_cal(uint16_t x1, uint16_t y1,
                   uint16_t x2, uint16_t y2,
                   uint16_t raw_x1, uint16_t raw_y1,
                   uint16_t raw_x2, uint16_t raw_y2);
void touch_save_cal(void);
void touch_load_cal(void);
uint8_t touch_is_pressed(void);

#endif
