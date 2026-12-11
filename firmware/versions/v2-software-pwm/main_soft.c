/**
  ******************************************************************************
  * @file    main_soft.c
  * @brief   软件调速循迹（不用 TIM2、不用 PID）
  *
  *   【相比上一版的三个改进】
  *     1. 起步条件：上电后等待中间传感器(S3)压到黑线就立即起步；
  *        若 5 秒内没检测到，也强制起步（避免"一直不动"）。
  *     2. 速度控制：50 Hz 软件 PWM，每个轮子可以给不同的占空比，
  *        不再只有"全开/全关"两档，走起来平滑很多。
  *     3. 转向分级：按偏差大小分 5 档给左右轮不同占空比。
  *
  *   【为什么右轮最低也要 85%】
  *     实测右电机要 85% 才起转，低于这个值会停转，
  *     所以右轮的占空比下限设为 85，高于左轮。
  *
  *   【蜂鸣器】
  *     上电响 1 声 = 准备
  *     响 2 声     = 开始跑
  *
  *   用法：整体替换 main.c 编译下载。只依赖 stm32f10x.h。
  ******************************************************************************
  */

#include "stm32f10x.h"

#define TRACK_INVERT    1
#define PERIOD_MS       20      /* 软件 PWM 周期 20 ms（50 Hz） */

#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

/* 偏差档位 0..4 对应 err = -2..+2；左轮可低到 35%，右轮最低 85% */
static const uint8_t DUTY_L[5] = { 35, 60, 90, 100, 100 };
static const uint8_t DUTY_R[5] = { 85, 95, 100,  92,  85 };

static void dly_ms(uint32_t ms)
{
    uint32_t ticks = ms * 1000U * (SystemCoreClock / 1000000U);

    while (ticks)
    {
        uint32_t chunk = (ticks > 0xFFFFFFU) ? 0xFFFFFFU : ticks;
        ticks -= chunk;

        SysTick->LOAD = chunk - 1U;
        SysTick->VAL  = 0U;
        SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
        {
        }
        SysTick->CTRL = 0U;
    }
}

static uint8_t read_mask(void)
{
    uint8_t r = 0;

    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4)) r |= 0x01;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5)) r |= 0x02;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6)) r |= 0x04;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7)) r |= 0x08;
    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0)) r |= 0x10;

#if (TRACK_INVERT == 1)
    return (uint8_t)(~r) & 0x1F;
#else
    return r & 0x1F;
#endif
}

/* 1 = 该轮通电；0 = 滑行 */
static void set_wheels(uint8_t l, uint8_t r)
{
    if (l)
    {
        GPIO_SetBits(GPIOA,   GPIO_Pin_0);
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1);
    }

    if (r)
    {
        GPIO_SetBits(GPIOA,   GPIO_Pin_2);
        GPIO_ResetBits(GPIOA, GPIO_Pin_3);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_2 | GPIO_Pin_3);
    }
}

static void beep(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        BUZ_ON();   dly_ms(120);
        BUZ_OFF();  dly_ms(140);
    }
}

/* 由掩码算偏差档位 0..4（2 = 居中）；mask 为 0 时返回 0xFF 表示丢线 */
static uint8_t err_level(uint8_t mask)
{
    static const int8_t w[5] = { -2, -1, 0, 1, 2 };
    int16_t sum = 0;
    uint8_t i;
    uint8_t n = 0;

    if (mask == 0U)
    {
        return 0xFFU;
    }

    for (i = 0; i < 5U; i++)
    {
        if (mask & (uint8_t)(1U << i))
        {
            sum += w[i];
            n++;
        }
    }
    if (n == 0U)
    {
        return 0xFFU;
    }

    sum = sum / (int16_t)n;             /* -2..2 */
    return (uint8_t)(sum + 2);          /* 0..4 */
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t  mask;
    uint8_t  lv;
    uint8_t  last_lv;
    uint16_t t;
    uint8_t  k;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin = GPIO_Pin_5;
    GPIO_Init(GPIOB, &g);

    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    set_wheels(0, 0);
    beep(1);

    /* ---------- 起步条件：中间传感器(S3)压到黑线，最多等 5 秒 ---------- */
    t = 0U;
    while (t < 5000U)
    {
        if (read_mask() & 0x04U)
        {
            break;
        }
        dly_ms(10);
        t += 10U;
    }
    beep(2);

    last_lv = 2U;                        /* 默认居中 */

    for (;;)
    {
        mask = read_mask();
        lv   = err_level(mask);

        if (lv != 0xFFU)
        {
            last_lv = lv;                /* 丢线时沿用上一次的档位 */
        }
        else
        {
            lv = last_lv;
        }

        /* 一个软件 PWM 周期：PERIOD_MS 个 1 ms 小格 */
        for (k = 0U; k < PERIOD_MS; k++)
        {
            uint8_t on_l = (uint8_t)((uint16_t)(k * 100U) / PERIOD_MS < DUTY_L[lv]);
            uint8_t on_r = (uint8_t)((uint16_t)(k * 100U) / PERIOD_MS < DUTY_R[lv]);

            set_wheels(on_l, on_r);
            dly_ms(1);
        }
    }
}
