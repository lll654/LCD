/**
 * @file main.c
 * @brief 触摸手表主程序 — 初始化 → 超级循环 (触摸扫描→事件分发→页面渲染)
 *
 * 主循环 (~100Hz / 10ms):
 *   1. touch_scan()           PEN轮询, 读取坐标, 滤波, 状态机
 *   2. gui_dispatch_touch()   命中测试 → 控件回调
 *   3. gui_tick_1s/100ms()    驱动页面定时回调
 *   4. beep_tick()            蜂鸣器状态机
 *   5. gui_render()           绘制当前页面
 */

#include "main.h"
#include "gpio.h"

#include "../../Drivers/SYSTEM/sys/sys.h"
#include "../../Drivers/SYSTEM/delay/delay.h"
#include "../../Drivers/SYSTEM/usart/usart.h"
#include "../../Drivers/BSP/LED/led.h"
#include "../../Drivers/BSP/LCD/lcd.h"
#include "../../Drivers/BSP/TOUCH/touch.h"
#include "../../Drivers/BSP/RTC/rtc.h"
#include "../../Drivers/BSP/BEEP/beep.h"
#include "../../Drivers/BSP/GUI/gui.h"
#include "app_watch.h"
#include "app_stopwatch.h"
#include "app_countdown.h"
#include "app_alarm.h"
#include "app_settings.h"
extern void app_timedate_create(void);
extern void app_display_create(void);
#include "app_calibrate.h"
#include "touch_debug.h"
#include <stdio.h>

void SystemClock_Config(void);

/* ==================================================================
 * main
 * 功能: 系统入口 — 初始化所有外设和GUI页面 → 进入主循环
 * 返回: int (实际上永不返回)
 * ================================================================== */
int main(void)
{
    HAL_Init();
    SystemClock_Config();

    /* 基础外设初始化 */
    delay_init(168);
    usart_init(115200);
    led_init();
    lcd_init();

    /* 触摸 — 强制用默认校准 (清除之前错误的校准数据) */
    touch_init();
    g_touch_cal.magic = 0;
    touch_save_cal();

    /* RTC + 蜂鸣 + GUI */
    rtc_init();
    beep_init();
    gui_init();

    /* 创建所有页面 (内部 guarded, 只注册一次) */
    app_watch_create();
    app_stopwatch_create();
    app_countdown_create();
    app_alarm_create();
    app_settings_create();
    app_timedate_create();
    app_display_create();
    app_calibrate_create();
    touch_debug_create();

    /* 进入主表盘 */
    gui_switch_page(1);

    printf("Touch Watch Ready!\r\n");
    printf("LCD ID: %04X\r\n", lcddev.id);

    MX_GPIO_Init();

    /* ============== 超级循环 ============== */
    while (1)
    {
        /* 1. 触摸扫描: PEN轮询→读取ADC→滤波→屏幕坐标→状态机 */
        touch_scan();

        /* 2. 触摸事件分发: 状态→GUI事件→控件命中→回调 */
        if (g_touch_data.valid)
        {
            gui_event_t ev = GUI_EVENT_NONE;

            if      (g_touch_data.state == TOUCH_STATE_PRESSED)  ev = GUI_EVENT_TOUCH_DOWN;
            else if (g_touch_data.state == TOUCH_STATE_RELEASED) ev = GUI_EVENT_TOUCH_UP;
            else if (g_touch_data.state == TOUCH_STATE_HOLD)     ev = GUI_EVENT_TOUCH_HOLD;

            if (ev != GUI_EVENT_NONE)
                gui_dispatch_touch(ev, g_touch_data.x, g_touch_data.y);
        }

        /* 3. 时间滴答: 驱动页面1秒/100ms回调 */
        gui_tick_1s();
        gui_tick_100ms();

        /* 4. 闹钟: ISR置g_alarm_fired→触发蜂鸣 */
        if (g_alarm_fired)
        {
            g_alarm_fired = 0;
            beep_set(BEEP_ALARM);
        }

        /* 5. 蜂鸣器状态机 (非阻塞) */
        beep_tick();

        /* 6. GUI渲染: 自定义render页→or 默认控件绘制 */
        gui_render();

        delay_ms(10);
    }
}

/* ==================================================================
 * SystemClock_Config
 * 功能: 配置系统时钟 HSE 8MHz → PLL → 168MHz
 *       HCLK=168M, APB1=42M, APB2=84M
 * ================================================================== */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* HSE (8MHz) → PLL: /8 *336 /2 = 168MHz */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 4;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
        Error_Handler();

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                                  |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
        Error_Handler();
}

/* ==================================================================
 * Error_Handler
 * 功能: 致命错误处理 — 关全局中断, 死循环
 * ================================================================== */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) {}
#endif
