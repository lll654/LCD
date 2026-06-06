/**
 ****************************************************************************************************
 * @file        delay.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.1
 * @date        2023-02-25
 * @brief       使用SysTick的普通计时模式进行延时管理(支持ucosii)
 *              提供delay_init初始化函数, delay_us和delay_ms延时函数.
 * @license     Copyright (c) 2022-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 *
 * 实验平台:正点原子 M144Z-M4迷你系统板(STM32F407)
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 *
 ****************************************************************************************************
 */

#include "../sys/sys.h"
#include "delay.h"

static uint32_t g_fac_us = 0;       /* us延时倍乘数 */

#if SYS_SUPPORT_OS
#include "os.h"
static uint16_t g_fac_ms = 0;

#define delay_osrunning     OSRunning
#define delay_ostickspersec OS_TICKS_PER_SEC
#define delay_osintnesting  OSIntNesting

void delay_osschedlock(void)   { OSSchedLock(); }
void delay_osschedunlock(void) { OSSchedUnlock(); }
void delay_ostimedly(uint32_t ticks) { OSTimeDly(ticks); }

void SysTick_Handler(void)
{
    if (delay_osrunning == OS_TRUE)
    {
        OS_CPU_SysTickHandler();
    }
    HAL_IncTick();
}
#endif

/**
 * @brief     初始化延时函数
 * @param     sysclk: 系统时钟频率, 即CPU频率(rcc_c_ck), 168MHz
 * @retval    无
 */
void delay_init(uint16_t sysclk)
{
#if SYS_SUPPORT_OS
    uint32_t reload;
#endif
    g_fac_us = sysclk;
#if SYS_SUPPORT_OS
    reload = sysclk;
    reload *= 1000000 / delay_ostickspersec;
    g_fac_ms = 1000 / delay_ostickspersec;
    SysTick->CTRL |= 1 << 1;
    SysTick->LOAD = reload;
    SysTick->CTRL |= 1 << 0;
#endif
}

/**
 * @brief     延时nus
 * @param     nus: 要延时的us数
 * @note      nus取值范围: 0 ~ (2^32 / fac_us)
 * @retval    无
 */
void delay_us(uint32_t nus)
{
    uint32_t ticks;
    uint32_t told, tnow, tcnt = 0;
    uint32_t reload = SysTick->LOAD;
    ticks = nus * g_fac_us;

#if SYS_SUPPORT_OS
    delay_osschedlock();
#endif

    told = SysTick->VAL;
    while (1)
    {
        tnow = SysTick->VAL;
        if (tnow != told)
        {
            if (tnow < told)
                tcnt += told - tnow;
            else
                tcnt += reload - tnow + told;
            told = tnow;
            if (tcnt >= ticks) break;
        }
    }

#if SYS_SUPPORT_OS
    delay_osschedunlock();
#endif
}

/**
 * @brief     延时nms
 * @param     nms: 要延时的ms数
 * @retval    无
 */
void delay_ms(uint16_t nms)
{
#if SYS_SUPPORT_OS
    if (delay_osrunning && delay_osintnesting == 0)
    {
        if (nms >= g_fac_ms)
            delay_ostimedly(nms / g_fac_ms);
        nms %= g_fac_ms;
    }
#endif
    delay_us((uint32_t)(nms * 1000));
}

/**
 * @brief       HAL库内部调用的毫秒延时
 * @param       Delay: 要延时的毫秒数
 * @retval      None
 */
void HAL_Delay(uint32_t Delay)
{
    delay_ms(Delay);
}
