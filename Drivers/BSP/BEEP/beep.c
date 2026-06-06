/**
 * @file beep.c
 * @brief 蜂鸣器驱动 — GPIO电平切换产生提示音 (无PWM)
 *
 * 引脚: PA8 → BEEP (有源蜂鸣器, 高电平响)
 * 模式: 短响(50ms) / 长响(200ms) / 双响 / 循环报警
 * 调用: beep_init() → beep_set(mode) → beep_tick() 每~10ms驱动状态机
 */

#include "beep.h"

static beep_mode_t beep_mode = BEEP_OFF;    /* 当前蜂鸣模式 */
static uint16_t    beep_timer = 0;          /* 已持续毫秒计数 */
static uint8_t     beep_state = 0;          /* 当前输出: 0=低, 1=高 */
static uint16_t    beep_duration = 0;       /* 当前阶段应持续的毫秒数 */
static uint8_t     beep_phase = 0;          /* 双响/报警阶段计数 */

/* ==================================================================
 * beep_init
 * 功能: 初始化蜂鸣器GPIO为推挽输出, 初始关闭
 * 输入: 无
 * 输出: 无
 * ================================================================== */
void beep_init(void)
{
    GPIO_InitTypeDef gpio_init_struct = {0};

    BEEP_GPIO_CLK_ENABLE();

    gpio_init_struct.Pin   = BEEP_GPIO_PIN;
    gpio_init_struct.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio_init_struct.Pull  = GPIO_PULLDOWN;
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BEEP_GPIO_PORT, &gpio_init_struct);

    BEEP(0);
}

/* ==================================================================
 * beep_set
 * 功能: 设置蜂鸣模式, 立即启动新模式
 * 输入: mode — BEEP_OFF/BEEP_SHORT/BEEP_LONG/BEEP_DOUBLE/BEEP_ALARM
 * 输出: 无
 * ================================================================== */
void beep_set(beep_mode_t mode)
{
    beep_mode  = mode;
    beep_timer = 0;
    beep_phase = 0;
    beep_state = 0;

    switch (mode)
    {
        case BEEP_OFF:
            BEEP(0);
            break;
        case BEEP_SHORT:
            beep_duration = 50;
            beep_state = 1;
            BEEP(1);
            break;
        case BEEP_LONG:
            beep_duration = 200;
            beep_state = 1;
            BEEP(1);
            break;
        case BEEP_DOUBLE:
            beep_duration = 50;
            beep_state = 1;
            BEEP(1);
            beep_phase = 0;
            break;
        case BEEP_ALARM:
            beep_duration = 200;
            beep_state = 1;
            BEEP(1);
            break;
    }
}

/* ==================================================================
 * beep_tick
 * 功能: 蜂鸣状态机, 每毫秒调用一次驱动模式切换
 *        SHORT/LONG:  响一次→停止
 *        DOUBLE:      响50ms→停50ms→响50ms→停止
 *        ALARM:       200ms响/200ms停交替循环直到被关闭
 * 输入: 无
 * 输出: 无
 * 注意: 应在main循环中以固定间隔调用, 间隔须远小于最短音长(50ms)
 * ================================================================== */
void beep_tick(void)
{
    if (beep_mode == BEEP_OFF) return;

    beep_timer++;

    switch (beep_mode)
    {
        case BEEP_SHORT:
        case BEEP_LONG:
            if (beep_timer >= beep_duration)
            {
                BEEP(0);
                beep_mode = BEEP_OFF;
            }
            break;

        case BEEP_DOUBLE:
            if (beep_state && beep_timer >= beep_duration)
            {
                BEEP(0);
                beep_state = 0;
                beep_timer = 0;
                beep_duration = 50;
            }
            else if (!beep_state && beep_timer >= beep_duration)
            {
                if (beep_phase == 0)
                {
                    BEEP(1);
                    beep_state = 1;
                    beep_timer = 0;
                    beep_duration = 50;
                    beep_phase = 1;
                }
                else
                {
                    BEEP(0);
                    beep_mode = BEEP_OFF;
                }
            }
            break;

        case BEEP_ALARM:
            if (beep_state && beep_timer >= 200)
            {
                BEEP(0);
                beep_state = 0;
                beep_timer = 0;
            }
            else if (!beep_state && beep_timer >= 200)
            {
                BEEP(1);
                beep_state = 1;
                beep_timer = 0;
            }
            break;

        default:
            break;
    }
}
