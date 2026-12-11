/**
  ******************************************************************************
  * @file    main_bangbang.c
  * @brief   最简循迹：只用静态 GPIO（不用 TIM2、不用 PWM、不用 PID）
  *
  *   【为什么写这个】
  *     你们这台车上，唯一被反复验证 100% 有效的是：
  *         PA0 = 1, PA1 = 0, PA2 = 1, PA3 = 0  ->  两个电机都转
  *     而主程序用的 TIM2 PWM 从未被单独验证成功。
  *     本程序完全不用定时器，只用上面这一种电平组合 + 软件开关。
  *
  *   【控制逻辑（继电器式）】
  *     · 中间有传感器压线          -> 两个电机都开，直行
  *     · 只有左边传感器压线        -> 左轮关、右轮开，车头向左
  *     · 只有右边传感器压线        -> 左轮开、右轮关，车头向右
  *     · 全部看不到线              -> 保持上一次的转向，继续走（不停死）
  *
  *   【速度】
  *     用软件通断控制平均速度，周期 10 ms：
  *        直行 100% ，转弯时内侧轮 0%（相当于原地小转弯）
  *
  *   【蜂鸣器】上电响 1 声；之后每 3 秒短响一下表示还在跑
  *
  *   用法：整体替换 main.c 编译下载。只依赖 stm32f10x.h。
  ******************************************************************************
  */

#include "stm32f10x.h"

/* 传感器极性：黑线 = 低电平 = 计为 1 */
#define TRACK_INVERT    1

#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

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

/* 左轮：ON = PA0 高 / PA1 低；OFF = 两个都低（滑行） */
static void wheel_left(uint8_t on)
{
    if (on)
    {
        GPIO_SetBits(GPIOA,   GPIO_Pin_0);
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1);
    }
}

/* 右轮：ON = PA2 高 / PA3 低；OFF = 两个都低（滑行） */
static void wheel_right(uint8_t on)
{
    if (on)
    {
        GPIO_SetBits(GPIOA,   GPIO_Pin_2);
        GPIO_ResetBits(GPIOA, GPIO_Pin_3);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_2 | GPIO_Pin_3);
    }
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t  mask;
    uint8_t  l_on, r_on;
    uint8_t  last_dir;          /* 0=直行 1=左 2=右 */
    uint32_t tick;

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

    wheel_left(0);
    wheel_right(0);

    /* 上电提示 */
    BUZ_ON();  dly_ms(200);
    BUZ_OFF();

    /* ---------- 起步条件：中间传感器(S3)压到黑线就立即起步 ----------
       最多等 5 秒；5 秒内一直没检测到也强制起步，避免"死等不动" */
    tick = 0;
    while (tick < 500U)
    {
        if ((read_mask() & 0x04U) != 0U)
        {
            break;
        }
        dly_ms(10);
        tick++;
    }

    /* 起步提示：响两声 */
    BUZ_ON();  dly_ms(120);
    BUZ_OFF(); dly_ms(120);
    BUZ_ON();  dly_ms(120);
    BUZ_OFF(); dly_ms(200);

    last_dir = 0;
    l_on = 1;
    r_on = 1;
    tick = 0;

    for (;;)
    {
        mask = read_mask();

        if (mask == 0U)
        {
            /* 看不到线：沿用上一次的转向继续走，不停死 */
            if (last_dir == 1U)       { l_on = 0; r_on = 1; }
            else if (last_dir == 2U)  { l_on = 1; r_on = 0; }
            else                      { l_on = 1; r_on = 1; }
        }
        else
        {
            /* 只看左右两半：bit0/1 = 左，bit3/4 = 右，bit2 = 中 */
            uint8_t left  = (uint8_t)(mask & 0x03);
            uint8_t right = (uint8_t)((mask >> 3) & 0x03);
            uint8_t mid   = (uint8_t)(mask & 0x04);

            if (left && !right && !mid)
            {
                l_on = 0; r_on = 1; last_dir = 1;      /* 线在左 -> 左转 */
            }
            else if (right && !left && !mid)
            {
                l_on = 1; r_on = 0; last_dir = 2;      /* 线在右 -> 右转 */
            }
            else if (left && right && !mid)
            {
                l_on = 1; r_on = 1; last_dir = 0;      /* 跨越黑带 -> 直行 */
            }
            else
            {
                l_on = 1; r_on = 1; last_dir = 0;      /* 中间压线 -> 直行 */
            }
        }

        wheel_left(l_on);
        wheel_right(r_on);

        /* 每 10 ms 重新读一次传感器 */
        dly_ms(10);

        /* 每 3 秒短响一次，表示程序在跑 */
        tick++;
        if (tick >= 300U)
        {
            tick = 0U;
            BUZ_ON();  dly_ms(30);
            BUZ_OFF();
        }
    }
}
