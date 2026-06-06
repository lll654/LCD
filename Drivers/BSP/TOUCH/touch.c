
#include "touch.h"
#include "../../SYSTEM/delay/delay.h"

/* 备份SRAM基地址 (定义在stm32f407xx.h中, 这里直接使用即可) */
#define TOUCH_CAL_MAGIC         0x5054  /* "TP" */

/* 全局变量 */
touch_cal_t  g_touch_cal;
touch_data_t g_touch_data;

static volatile uint8_t touch_irq_flag = 0;     /* EXTI中断标志 */

/* 滤波环形缓冲 */
static uint16_t filter_buf_x[TOUCH_FILTER_SAMPLES];
static uint16_t filter_buf_y[TOUCH_FILTER_SAMPLES];
static uint8_t  filter_idx = 0;
static uint8_t  filter_filled = 0;   /* 缓冲已填充的样本数 */

/**
 * @brief   软件SPI写一个字节并读一个字节
 * @param   txdata : 要发送的字节
 * @retval  读回的字节
 */
static uint8_t touch_spi_rw(uint8_t txdata)
{
    uint8_t i;
    uint8_t rxdata = 0;

    for (i = 0; i < 8; i++)
    {
        if (txdata & 0x80) T_MOSI(1);
        else               T_MOSI(0);
        txdata <<= 1;

        T_CLK(0);
        delay_us(1);
        rxdata <<= 1;
        if (T_MISO_READ()) rxdata |= 0x01;
        T_CLK(1);
        delay_us(1);
    }
    return rxdata;
}

/**
 * @brief   读取XPT2046 ADC原始值
 * @param   cmd : 通道选择命令 (0x90=Y, 0xD0=X)
 * @retval  12位ADC值 (0-4095)
 */
static uint16_t touch_read_adc(uint8_t cmd)
{
    uint16_t value;

    T_CS(0);
    delay_us(1);
    touch_spi_rw(cmd);
    delay_us(1);
    value = touch_spi_rw(0x00);
    value <<= 8;
    value |= touch_spi_rw(0x00);
    value >>= 4;                        /* 12位有效数据 */
    T_CS(1);

    return value;
}

/**
 * @brief   读取X/Y原始ADC值
 * @param   x : 存放X ADC值的指针
 * @param   y : 存放Y ADC值的指针
 * @retval  1=数据有效, 0=无效(未按下)
 */
uint8_t touch_read_xy(uint16_t *x, uint16_t *y)
{
    uint16_t x1, y1, x2, y2;

    /* 读两次取平均, 抑制噪声 */
    /* 注意: 触控面板物理X轴对应屏幕Y轴(垂直), 物理Y轴对应屏幕X轴(水平) */
    /* XPT2046: 0x90=物理X→屏幕Y, 0xD0=物理Y→屏幕X */
    x1 = touch_read_adc(0xD0);          /* 物理Y通道 → 屏幕X */
    y1 = touch_read_adc(0x90);          /* 物理X通道 → 屏幕Y */
    x2 = touch_read_adc(0xD0);
    y2 = touch_read_adc(0x90);

    *x = (x1 + x2) >> 1;
    *y = (y1 + y2) >> 1;

    /* 检测是否按下: XPT2046未按下时返回最大值~4095 */
    if ((*x > 4000) || (*y > 4000))
        return 0;

    return 1;
}

/**
 * @brief   移动平均滤波 (环形缓冲)
 * @param   x : 当前X ADC值
 * @param   y : 当前Y ADC值
 * @param   out_x : 滤波后X值
 * @param   out_y : 滤波后Y值
 * @retval  1=数据有效, 0=抖动过大丢弃
 */
static uint8_t touch_filter(uint16_t x, uint16_t y, uint16_t *out_x, uint16_t *out_y)
{
    uint32_t sum_x = 0, sum_y = 0;
    uint8_t i;

    /* 存入环形缓冲 */
    filter_buf_x[filter_idx] = x;
    filter_buf_y[filter_idx] = y;
    filter_idx = (filter_idx + 1) % TOUCH_FILTER_SAMPLES;
    if (filter_filled < TOUCH_FILTER_SAMPLES) filter_filled++;

    /* 计算均值 */
    for (i = 0; i < TOUCH_FILTER_SAMPLES; i++)
    {
        sum_x += filter_buf_x[i];
        sum_y += filter_buf_y[i];
    }
    *out_x = sum_x / TOUCH_FILTER_SAMPLES;
    *out_y = sum_y / TOUCH_FILTER_SAMPLES;

    /* 抖动检测: 缓冲未满时跳过 (初始值可能与实际值差异大) */
    if (filter_filled < TOUCH_FILTER_SAMPLES)
        return 1;

    for (i = 0; i < TOUCH_FILTER_SAMPLES; i++)
    {
        int16_t dx = (int16_t)filter_buf_x[i] - (int16_t)(*out_x);
        int16_t dy = (int16_t)filter_buf_y[i] - (int16_t)(*out_y);
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx > TOUCH_JITTER_THRESHOLD || dy > TOUCH_JITTER_THRESHOLD)
            return 0;
    }

    return 1;
}

/**
 * @brief   将原始ADC值转换为屏幕坐标
 * @param   raw_x : 原始X ADC值
 * @param   raw_y : 原始Y ADC值
 * @param   screen_x : 输出屏幕X坐标
 * @param   screen_y : 输出屏幕Y坐标
 * @retval  无
 */
static void touch_to_screen(uint16_t raw_x, uint16_t raw_y, uint16_t *screen_x, uint16_t *screen_y)
{
    int32_t tx, ty;

    if (g_touch_cal.magic != TOUCH_CAL_MAGIC)
    {
        /* 未校准 — 使用默认粗略映射 (2.8" XPT2046实测ADC范围) */
        /* X: ~100(左) ~1940(右) → 0~239 */
        /* Y: ~60(上) ~1870(下) → 0~319 */
        if (raw_x < 80)   raw_x = 80;
        if (raw_x > 1960) raw_x = 1960;
        if (raw_y < 40)   raw_y = 40;
        if (raw_y > 1900) raw_y = 1900;

        tx = (int32_t)((raw_x - 100) * 239 / 1840);
        ty = (int32_t)((raw_y - 60) * 319 / 1810);
    }
    else
    {
        tx = (int32_t)(raw_x * g_touch_cal.x_scale) + g_touch_cal.x_offset;
        ty = (int32_t)(raw_y * g_touch_cal.y_scale) + g_touch_cal.y_offset;
    }

    if (tx < 0) tx = 0;
    if (ty < 0) ty = 0;
    if (tx > 239) tx = 239;
    if (ty > 319) ty = 319;

    *screen_x = (uint16_t)tx;
    *screen_y = (uint16_t)ty;
}

/**
 * @brief   触摸扫描 (在main循环中调用, ~10ms周期)
 *           使用PEN引脚直接轮询, 不依赖EXTI中断
 * @param   无
 * @retval  无
 */
void touch_scan(void)
{
    uint16_t raw_x, raw_y, filt_x, filt_y;
    static uint8_t prev_pressed = 0;

    /* 清除可能的中断标志(保留兼容) */
    if (touch_irq_flag) touch_irq_flag = 0;

    /* PEN=LOW表示触摸按下 (直接轮询, 不依赖EXTI) */
    if (T_PEN_READ())                       /* PEN=HIGH: 未按下 */
    {
        if (prev_pressed)
        {
            /* 触摸释放事件 */
            g_touch_data.state = TOUCH_STATE_RELEASED;
            g_touch_data.valid = 1;
            prev_pressed = 0;
        }
        else
        {
            g_touch_data.valid = 0;
        }
        return;
    }

    /* PEN=LOW: 触摸按下, 读取ADC值 */
    if (!touch_read_xy(&raw_x, &raw_y))
    {
        prev_pressed = 0;
        g_touch_data.state = TOUCH_STATE_RELEASED;
        g_touch_data.valid = 1;
        return;
    }

    /* 滤波 */
    if (!touch_filter(raw_x, raw_y, &filt_x, &filt_y))
    {
        g_touch_data.valid = 0;
        return;
    }

    /* 转换为屏幕坐标 */
    touch_to_screen(filt_x, filt_y, &g_touch_data.x, &g_touch_data.y);
    g_touch_data.valid = 1;

    if (!prev_pressed)
    {
        g_touch_data.state = TOUCH_STATE_PRESSED;   /* 按下 */
        prev_pressed = 1;
    }
    else
    {
        g_touch_data.state = TOUCH_STATE_HOLD;      /* 按住 */
    }
}

/**
 * @brief   设置校准参数 (2点校准法)
 * @param   x1, y1      : 第一个校准点的屏幕坐标
 * @param   x2, y2      : 第二个校准点的屏幕坐标
 * @param   raw_x1, raw_y1 : 第一个校准点的原始ADC值
 * @param   raw_x2, raw_y2 : 第二个校准点的原始ADC值
 * @retval  无
 */
void touch_set_cal(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2,
                   uint16_t raw_x1, uint16_t raw_y1,
                   uint16_t raw_x2, uint16_t raw_y2)
{
    int32_t dx_raw = (int32_t)raw_x2 - (int32_t)raw_x1;
    int32_t dy_raw = (int32_t)raw_y2 - (int32_t)raw_y1;

    if (dx_raw == 0 || dy_raw == 0) return;

    g_touch_cal.x_scale  = (float)(x2 - x1) / (float)dx_raw;
    g_touch_cal.y_scale  = (float)(y2 - y1) / (float)dy_raw;
    g_touch_cal.x_offset = x1 - (int16_t)(raw_x1 * g_touch_cal.x_scale);
    g_touch_cal.y_offset = y1 - (int16_t)(raw_y1 * g_touch_cal.y_scale);
    g_touch_cal.magic    = TOUCH_CAL_MAGIC;
}

/**
 * @brief   保存校准参数到备份SRAM
 * @param   无
 * @retval  无
 */
void touch_save_cal(void)
{
    uint32_t *dst = (uint32_t *)BKPSRAM_BASE;
    uint32_t *src = (uint32_t *)&g_touch_cal;
    uint8_t i;

    __HAL_RCC_BKPSRAM_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    for (i = 0; i < sizeof(touch_cal_t) / 4; i++)
        dst[i] = src[i];

    HAL_PWR_DisableBkUpAccess();
}

/**
 * @brief   从备份SRAM加载校准参数
 * @param   无
 * @retval  无
 */
void touch_load_cal(void)
{
    uint32_t *src = (uint32_t *)BKPSRAM_BASE;
    uint32_t *dst = (uint32_t *)&g_touch_cal;
    uint8_t i;

    __HAL_RCC_BKPSRAM_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    for (i = 0; i < sizeof(touch_cal_t) / 4; i++)
        dst[i] = src[i];

    HAL_PWR_DisableBkUpAccess();

    if (g_touch_cal.magic != TOUCH_CAL_MAGIC)
    {
        /* 无效校准, 重置 */
        g_touch_cal.x_scale  = 1.0f;
        g_touch_cal.y_scale  = 1.0f;
        g_touch_cal.x_offset = 0;
        g_touch_cal.y_offset = 0;
        g_touch_cal.magic    = 0;
    }
}

/**
 * @brief   返回触摸是否按下
 * @param   无
 * @retval  1=按下, 0=未按下
 */
uint8_t touch_is_pressed(void)
{
    return (g_touch_data.valid && g_touch_data.state != TOUCH_STATE_RELEASED);
}

/**
 * @brief   初始化触摸 (GPIO + EXTI中断)
 * @param   无
 * @retval  无
 */
void touch_init(void)
{
    GPIO_InitTypeDef gpio_init_struct = {0};

    /* 使能时钟 (GPIOC, GPIOB, GPIOF) */
    T_CS_GPIO_CLK_ENABLE();     /* GPIOC */
    T_CLK_GPIO_CLK_ENABLE();    /* GPIOB (also covers T_MISO, T_PEN) */
    T_MOSI_GPIO_CLK_ENABLE();   /* GPIOF */
    __HAL_RCC_GPIOB_CLK_ENABLE();  /* ensure GPIOB clock for T_CLK/T_MISO/T_PEN */
    __HAL_RCC_GPIOC_CLK_ENABLE();  /* ensure GPIOC clock for T_CS */
    __HAL_RCC_GPIOF_CLK_ENABLE();  /* ensure GPIOF clock for T_MOSI */

    /* T_CS on GPIOC (PC13): 推挽输出 */
    gpio_init_struct.Pin  = T_CS_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init_struct.Pull = GPIO_PULLUP;
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOC, &gpio_init_struct);

    /* T_CLK on GPIOB (PB0): 推挽输出 */
    gpio_init_struct.Pin  = T_CLK_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init_struct.Pull = GPIO_PULLUP;
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio_init_struct);

    /* T_MOSI on GPIOF (PF11): 推挽输出 */
    gpio_init_struct.Pin  = T_MOSI_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init_struct.Pull = GPIO_PULLUP;
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOF, &gpio_init_struct);

    /* T_MISO on GPIOB (PB2): 输入上拉 */
    gpio_init_struct.Pin  = T_MISO_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_INPUT;
    gpio_init_struct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &gpio_init_struct);

    /* T_PEN on GPIOB (PB1): 输入上拉 + EXTI1下降沿中断 */
    gpio_init_struct.Pin  = T_PEN_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_IT_FALLING;
    gpio_init_struct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &gpio_init_struct);

    /* 配置EXTI中断优先级 (PB1 → EXTI1 → EXTI1_IRQn) */
    HAL_NVIC_SetPriority(T_PEN_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(T_PEN_IRQn);

    /* 初始状态: 不选中XPT2046 */
    T_CS(1);
    T_CLK(0);
    T_MOSI(0);

    /* 加载校准参数 */
    touch_load_cal();

    /* 初始化滤波缓冲 (ADC值范围约150~1860, 取中间值) */
    {
        uint8_t i;
        for (i = 0; i < TOUCH_FILTER_SAMPLES; i++)
        {
            filter_buf_x[i] = 1000;
            filter_buf_y[i] = 1000;
        }
        filter_idx = 0;
        filter_filled = 0;
    }
}

/**
 * @brief   EXTI1中断处理函数 (T_PEN = PB1 → EXTI1)
 * @param   无
 * @retval  无
 */
void T_PEN_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(T_PEN_GPIO_PIN) != RESET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(T_PEN_GPIO_PIN);
        touch_irq_flag = 1;
    }
}
