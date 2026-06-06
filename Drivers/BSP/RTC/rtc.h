/**
 * @file rtc.h
 * @brief STM32F407内部RTC驱动 — 时间/日期/闹钟 (LSE 32768Hz)
 */

#ifndef __RTC_H
#define __RTC_H

#include "../../SYSTEM/sys/sys.h"

/** 时间 — HH:MM:SS (24H 二进制格式) */
typedef struct
{
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} rtc_time_t;

/** 日期 — YYYY-MM-DD + 星期 */
typedef struct
{
    uint16_t year;      /* 2000-2099 */
    uint8_t month;      /* 1-12 */
    uint8_t date;       /* 1-31 */
    uint8_t weekday;    /* 1=周一 … 7=周日 */
} rtc_date_t;

/** 闹钟 — HH:MM:SS + 使能 */
typedef struct
{
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t enabled;    /* 0=关, 1=开 */
} rtc_alarm_t;

extern RTC_HandleTypeDef g_rtc_handle;
extern uint8_t g_alarm_fired;   /* ISR置1 → 应用层检测后清零 */

/**
 * @brief  初始化RTC, 使用LSE 32768Hz晶振 (失败则降级LSI)
 * 功能: 配置RTC时钟源、分频器(1Hz输出)、闹钟中断
 */
void rtc_init(void);

/**
 * @brief  读取当前时间
 * 输入: 无
 * 输出: time — 时分秒结构体指针
 */
void rtc_get_time(rtc_time_t *time);

/**
 * @brief  设置时间 (自动处理备份域写保护)
 * 输入: hour(0-23), minute(0-59), second(0-59)
 */
void rtc_set_time(uint8_t hour, uint8_t minute, uint8_t second);

/**
 * @brief  读取当前日期
 * 输出: date — 年月日+星期结构体指针
 */
void rtc_get_date(rtc_date_t *date);

/**
 * @brief  设置日期 (自动计算星期, 自动处理备份域写保护)
 * 输入: year(2000-2099), month(1-12), date(1-31)
 */
void rtc_set_date(uint16_t year, uint8_t month, uint8_t date);

/**
 * @brief  配置闹钟A (匹配时/分/秒)
 * 输入: alarm — 闹钟配置 (含使能标志)
 */
void rtc_set_alarm(rtc_alarm_t *alarm);

/**
 * @brief  读取闹钟A当前配置
 * 输出: alarm — 闹钟配置结构体指针
 */
void rtc_get_alarm(rtc_alarm_t *alarm);

/**
 * @brief  使能/禁止闹钟中断
 * 输入: enable — 1=使能, 0=禁止
 */
void rtc_alarm_enable(uint8_t enable);

/**
 * @brief  根据年月日计算星期 (Zeller公式)
 * 输入: year, month, date
 * 输出: weekday — 1=周一 … 7=周日
 */
void rtc_get_weekday(uint16_t year, uint8_t month, uint8_t date, uint8_t *weekday);

#endif
