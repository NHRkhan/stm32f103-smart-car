/**
  ******************************************************************************
  * @file    test_duty.c
  * @brief   占空比阶梯测试：找出你的电机「最低能转起来的占空比」
  *
  *   用法：整体替换 main.c，编译下载。把车架空。
  *
  *   程序会循环 4 个阶段，每个阶段 4 秒。每段开始前 LED 会闪 N 下，
  *   闪几下就代表第几档：
  *
  *     LED 闪 1 下  ->  占空比 100%（等于 test_static，一定会转）
  *     LED 闪 2 下  ->  占空比  80%
  *     LED 闪 3 下  ->  占空比  60%
  *     LED 闪 4 下  ->  占空比  40%
  *     LED 闪 5 下  ->  占空比  20%
  *
  *   你只需要告诉我：**从第几档开始，轮子开始转？**
  *
  *   注意：这里用软件模拟 PWM（1kHz），不涉及定时器，
  *         所以能排除「TIM2 配置问题」这个变量。
  ******************************************************************************
  */

#include "stm32f10x.h"

static void dly_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000U);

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

static void dly_ms(uint32_t ms)
{
    while (ms--)
    {
        dly_us(1000);
    }
}

/* 闪烁 n 下，作为档位提示 */
static void blink_n(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        GPIO_SetBits(GPIOB, GPIO_Pin_12);
        dly_ms(250);
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);
        dly_ms(350);
    }
    dly_ms(500);
}

/* 以 duty% 占空比驱动两个电机 ms 毫秒（1kHz 软件 PWM）*/
static void drive(uint8_t duty, uint32_t ms)
{
    uint32_t on_us  = (uint32_t)duty * 10U;      /* 0~100% -> 0~1000us */
    uint32_t off_us = 1000U - on_us;

    while (ms--)
    {
        if (on_us)
        {
            GPIO_SetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);
            dly_us(on_us);
        }
        if (off_us)
        {
            GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);
            dly_us(off_us);
        }
    }
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);
}

int main(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* PA0~PA3 普通输出 */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* PB12 LED */
    g.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOB, &g);

    /* IN2 / IN4 固定拉低（只让 IN1 / IN3 出 PWM） */
    GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_3);

    while (1)
    {
        blink_n(1);  drive(100, 4000);   /* 100% */
        blink_n(2);  drive(80,  4000);   /*  80% */
        blink_n(3);  drive(60,  4000);   /*  60% */
        blink_n(4);  drive(40,  4000);   /*  40% */
        blink_n(5);  drive(20,  4000);   /*  20% */

        dly_ms(1500);
    }
}
