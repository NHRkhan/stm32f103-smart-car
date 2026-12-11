/**
  ******************************************************************************
  * @file    test_dir2.c
  * @brief   方向 A / B 轮流测试 —— 完全照抄 test_static 的写法和延时方式
  *
  *   【为什么重写】
  *     test_static（能转）和上一版方向测试（不转）差别有两处：
  *       1. test_static 用 SysTick 硬件延时，上一版用空循环
  *       2. 上一版多初始化了一个 PB5（蜂鸣器）
  *     本文件把这两处全部改回 test_static 的写法，只保留"轮流换向"这一点新内容。
  *
  *   【现象】
  *     前 3 秒：方向 A（IN1/IN3 高），LED 亮
  *        1 秒：全停，LED 灭
  *     后 3 秒：方向 B（IN2/IN4 高），LED 亮
  *        1 秒：全停，LED 灭
  *
  *   【观察】
  *     · 方向 A 阶段两个轮子转不转？
  *     · 方向 B 阶段两个轮子转不转？
  *     · 车往车头方向还是车尾方向走？
  *
  *   ⚠️ 放空地上测。
  *
  *   用法：整体替换 main.c 编译下载。只依赖 stm32f10x.h。
  ******************************************************************************
  */

#include "stm32f10x.h"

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

int main(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* PA0~PA3 驱动 DRV8833 */
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOA, &g);

    /* PB12 LED */
    g.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOB, &g);

    /* 先全停 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
    GPIO_ResetBits(GPIOB, GPIO_Pin_12);

    dly_ms(1000);

    while (1)
    {
        /* ================= 方向 A：IN1/IN3 高 ================= */
        GPIO_SetBits(GPIOA,   GPIO_Pin_0);
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);
        GPIO_SetBits(GPIOA,   GPIO_Pin_2);
        GPIO_ResetBits(GPIOA, GPIO_Pin_3);

        GPIO_SetBits(GPIOB, GPIO_Pin_12);      /* LED 亮 = 方向 A */
        dly_ms(3000);
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);

        /* ---- 全停 1 秒（0/0 = 滑行，不是刹车）---- */
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
        dly_ms(1000);

        /* ================= 方向 B：IN2/IN4 高 ================= */
        GPIO_ResetBits(GPIOA, GPIO_Pin_0);
        GPIO_SetBits(GPIOA,   GPIO_Pin_1);
        GPIO_ResetBits(GPIOA, GPIO_Pin_2);
        GPIO_SetBits(GPIOA,   GPIO_Pin_3);

        GPIO_SetBits(GPIOB, GPIO_Pin_12);      /* LED 亮 = 方向 B */
        dly_ms(3000);
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);

        /* ---- 全停 1 秒 ---- */
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
        dly_ms(1000);
    }
}
