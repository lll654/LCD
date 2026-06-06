/**
 * @file rtc.c
 * @brief STM32F407内部RTC驱动实现 — 时间/日期读写, 闹钟配置, Zeller星期计算
 *
 * 时钟源: LSE 32768Hz (失败自动降级LSI ~32KHz)
 * 分频: Asynch=127, Synch=255 → 1Hz时基
 * 备份域: 写入前需 HAL_PWR_EnableBkUpAccess()
 */

#include "rtc.h"

RTC_HandleTypeDef g_rtc_handle = {0};
uint8_t g_alarm_fired = 0;

/* ==================================================================
 * HAL_RTC_MspInit
 * 功能: RTC底层初始化回调 (HAL库自动调用)
 *       使能RTC时钟, 配置闹钟中断优先级
 * ================================================================== */
void HAL_RTC_MspInit(RTC_HandleTypeDef *hrtc)
{
    if (hrtc->Instance == RTC)
    {
        __HAL_RCC_RTC_ENABLE();
        HAL_NVIC_SetPriority(RTC_Alarm_IRQn, 4, 0);
        HAL_NVIC_EnableIRQ(RTC_Alarm_IRQn);
    }
}

/* ==================================================================
 * rtc_init
 * 功能: 初始化RTC外设
 *       1. 尝试LSE 32768Hz外部晶振
 *       2. LSE失败→降级LSI内部RC
 *       3. 配置分频器产生1Hz时钟
 *       4. 使能闹钟A中断
 * 输入: 无
 * 输出: 无
 * ================================================================== */
void rtc_init(void)
{
    RCC_OscInitTypeDef rcc_osc_init = {0};
    RCC_PeriphCLKInitTypeDef periph_clk_init = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    /* 尝试LSE */
    rcc_osc_init.OscillatorType = RCC_OSCILLATORTYPE_LSE;
    rcc_osc_init.LSEState = RCC_LSE_ON;
    rcc_osc_init.PLL.PLLState = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&rcc_osc_init) != HAL_OK)
    {
        /* LSE失败, 降级LSI */
        rcc_osc_init.OscillatorType = RCC_OSCILLATORTYPE_LSI;
        rcc_osc_init.LSEState = RCC_LSE_OFF;
        rcc_osc_init.LSIState = RCC_LSI_ON;
        HAL_RCC_OscConfig(&rcc_osc_init);

        periph_clk_init.PeriphClockSelection = RCC_PERIPHCLK_RTC;
        periph_clk_init.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
    }
    else
    {
        periph_clk_init.PeriphClockSelection = RCC_PERIPHCLK_RTC;
        periph_clk_init.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
    }
    HAL_RCCEx_PeriphCLKConfig(&periph_clk_init);

    /* 配置RTC: 24H格式, 分频→1Hz */
    g_rtc_handle.Instance = RTC;
    g_rtc_handle.Init.HourFormat = RTC_HOURFORMAT_24;
    g_rtc_handle.Init.AsynchPrediv = 127;
    g_rtc_handle.Init.SynchPrediv = 255;
    g_rtc_handle.Init.OutPut = RTC_OUTPUT_DISABLE;
    g_rtc_handle.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
    g_rtc_handle.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
    HAL_RTC_Init(&g_rtc_handle);

    HAL_PWR_DisableBkUpAccess();
}

/* ==================================================================
 * rtc_get_time
 * 功能: 从RTC硬件读取当前时间
 * 输入: 无
 * 输出: time — hour/minute/second
 * ================================================================== */
void rtc_get_time(rtc_time_t *time)
{
    RTC_TimeTypeDef sTime = {0};

    HAL_RTC_GetTime(&g_rtc_handle, &sTime, RTC_FORMAT_BIN);
    time->hour   = sTime.Hours;
    time->minute = sTime.Minutes;
    time->second = sTime.Seconds;
}

/* ==================================================================
 * rtc_set_time
 * 功能: 写入时间到RTC硬件 (含备份域解锁/锁定)
 * 输入: hour(0-23), minute(0-59), second(0-59)
 * 输出: 无
 * ================================================================== */
void rtc_set_time(uint8_t hour, uint8_t minute, uint8_t second)
{
    RTC_TimeTypeDef sTime = {0};

    sTime.Hours   = hour;
    sTime.Minutes = minute;
    sTime.Seconds = second;
    sTime.TimeFormat = RTC_HOURFORMAT_24;
    sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
    sTime.StoreOperation = RTC_STOREOPERATION_RESET;

    HAL_PWR_EnableBkUpAccess();
    HAL_RTC_SetTime(&g_rtc_handle, &sTime, RTC_FORMAT_BIN);
    HAL_PWR_DisableBkUpAccess();
}

/* ==================================================================
 * rtc_get_date
 * 功能: 从RTC硬件读取当前日期和星期
 * 输出: date — year(2000+), month, date, weekday
 * ================================================================== */
void rtc_get_date(rtc_date_t *date)
{
    RTC_DateTypeDef sDate = {0};

    HAL_RTC_GetDate(&g_rtc_handle, &sDate, RTC_FORMAT_BIN);
    date->year    = 2000 + sDate.Year;
    date->month   = sDate.Month;
    date->date    = sDate.Date;
    date->weekday = sDate.WeekDay;
}

/* ==================================================================
 * rtc_set_date
 * 功能: 写入日期到RTC硬件, 自动计算星期
 * 输入: year(2000-2099), month(1-12), date(1-31)
 * 输出: 无
 * ================================================================== */
void rtc_set_date(uint16_t year, uint8_t month, uint8_t date)
{
    RTC_DateTypeDef sDate = {0};
    uint8_t weekday;

    sDate.Year  = year - 2000;
    sDate.Month = month;
    sDate.Date  = date;

    rtc_get_weekday(year, month, date, &weekday);
    sDate.WeekDay = weekday;

    HAL_PWR_EnableBkUpAccess();
    HAL_RTC_SetDate(&g_rtc_handle, &sDate, RTC_FORMAT_BIN);
    HAL_PWR_DisableBkUpAccess();
}

/* ==================================================================
 * rtc_set_alarm
 * 功能: 配置闹钟A (匹配时/分/秒, 不匹配日期/星期)
 * 输入: alarm — hour/minute/second + enabled
 * 输出: 无
 * ================================================================== */
void rtc_set_alarm(rtc_alarm_t *alarm)
{
    RTC_AlarmTypeDef sAlarm = {0};

    sAlarm.AlarmTime.Hours          = alarm->hour;
    sAlarm.AlarmTime.Minutes        = alarm->minute;
    sAlarm.AlarmTime.Seconds        = alarm->second;
    sAlarm.AlarmTime.SubSeconds     = 0;
    sAlarm.AlarmTime.TimeFormat     = RTC_HOURFORMAT_24;
    sAlarm.AlarmMask                = RTC_ALARMMASK_DATEWEEKDAY;
    sAlarm.AlarmSubSecondMask       = RTC_ALARMSUBSECONDMASK_ALL;
    sAlarm.AlarmDateWeekDaySel      = RTC_ALARMDATEWEEKDAYSEL_DATE;
    sAlarm.AlarmDateWeekDay         = 1;
    sAlarm.Alarm                    = RTC_ALARM_A;

    HAL_RTC_SetAlarm_IT(&g_rtc_handle, &sAlarm, RTC_FORMAT_BIN);

    if (alarm->enabled)
        __HAL_RTC_ALARM_ENABLE_IT(&g_rtc_handle, RTC_IT_ALRA);
    else
        HAL_RTC_DeactivateAlarm(&g_rtc_handle, RTC_ALARM_A);
}

/* ==================================================================
 * rtc_get_alarm
 * 功能: 读取闹钟A当前配置
 * 输出: alarm — hour/minute/second
 * ================================================================== */
void rtc_get_alarm(rtc_alarm_t *alarm)
{
    RTC_AlarmTypeDef sAlarm = {0};

    HAL_RTC_GetAlarm(&g_rtc_handle, &sAlarm, RTC_ALARM_A, RTC_FORMAT_BIN);
    alarm->hour   = sAlarm.AlarmTime.Hours;
    alarm->minute = sAlarm.AlarmTime.Minutes;
    alarm->second = sAlarm.AlarmTime.Seconds;
}

/* ==================================================================
 * rtc_alarm_enable
 * 功能: 切换闹钟A使能状态
 * 输入: enable — 1=使能中断, 0=关闭
 * 输出: 无
 * ================================================================== */
void rtc_alarm_enable(uint8_t enable)
{
    if (enable)
        __HAL_RTC_ALARM_ENABLE_IT(&g_rtc_handle, RTC_IT_ALRA);
    else
        HAL_RTC_DeactivateAlarm(&g_rtc_handle, RTC_ALARM_A);
}

/* ==================================================================
 * RTC_Alarm_IRQHandler
 * 功能: RTC闹钟A中断入口 → 调用HAL默认处理
 * ================================================================== */
void RTC_Alarm_IRQHandler(void)
{
    HAL_RTC_AlarmIRQHandler(&g_rtc_handle);
}

/* ==================================================================
 * HAL_RTC_AlarmAEventCallback
 * 功能: 闹钟A触发回调 (HAL库调用) → 置g_alarm_fired标志
 *       主循环检测此标志后触发蜂鸣
 * ================================================================== */
void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc)
{
    g_alarm_fired = 1;
}

/* ==================================================================
 * rtc_get_weekday
 * 功能: Zeller公式计算星期
 * 输入: year, month, date
 * 输出: weekday — 1=周一, …, 7=周日
 * ================================================================== */
void rtc_get_weekday(uint16_t year, uint8_t month, uint8_t date, uint8_t *weekday)
{
    int32_t y, m, d, w;

    if (month < 3) { month += 12; year--; }
    y = year;
    m = month;
    d = date;

    w = y + y / 4 - y / 100 + y / 400 + (13 * m + 8) / 5 + d;
    w = w % 7;

    if (w == 0) *weekday = 7;
    else        *weekday = w;
}
