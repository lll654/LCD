/**
 ****************************************************************************************************
 * @file        led.h
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2023-04-23
 * @brief       LED驱动头文件 (PE3=LED0, PE4=LED1 — 避免与触摸PF9/PF10冲突)
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 */

#ifndef __LED_H
#define __LED_H

#include "../../SYSTEM/sys/sys.h"

/* 引脚定义 — 改为PE3/PE4避免与触摸屏PF8/PF9/PF10冲突 */
#define LED0_GPIO_PORT          GPIOE
#define LED0_GPIO_PIN           GPIO_PIN_3
#define LED0_GPIO_CLK_ENABLE()  do { __HAL_RCC_GPIOE_CLK_ENABLE(); } while (0)

#define LED1_GPIO_PORT          GPIOE
#define LED1_GPIO_PIN           GPIO_PIN_4
#define LED1_GPIO_CLK_ENABLE()  do { __HAL_RCC_GPIOE_CLK_ENABLE(); } while (0)

/* IO操作 */
#define LED0(x)                 do { (x) ? \
                                    HAL_GPIO_WritePin(LED0_GPIO_PORT, LED0_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(LED0_GPIO_PORT, LED0_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)
#define LED1(x)                 do { (x) ? \
                                    HAL_GPIO_WritePin(LED1_GPIO_PORT, LED1_GPIO_PIN, GPIO_PIN_SET): \
                                    HAL_GPIO_WritePin(LED1_GPIO_PORT, LED1_GPIO_PIN, GPIO_PIN_RESET); \
                                } while (0)
#define LED0_TOGGLE()           do { HAL_GPIO_TogglePin(LED0_GPIO_PORT, LED0_GPIO_PIN); } while (0)
#define LED1_TOGGLE()           do { HAL_GPIO_TogglePin(LED1_GPIO_PORT, LED1_GPIO_PIN); } while (0)

void led_init(void);

#endif
