/**
  ******************************************************************************
  * @file    test_hw2.c
  * @brief   蜂鸣器极性 + 电机供电 诊断程序
  *
  *   用法：整体替换 main.c，编译下载，然后盯着 LED 听蜂鸣器。
  *
  *   循环 4 个阶段，每个阶段 2 秒：
  *     阶段1  LED1 亮   PB5 = 低电平
  *     阶段2  LED1 灭   PB5 = 高电平
  *     阶段3  LED1 亮   左电机 正转（PA0=1 PA1=0）
  *     阶段4  LED1 亮   右电机 正转（PA2=1 PA3=0）
  *
  *   怎么看：
  *     蜂鸣器在「LED1 亮」的阶段响  -> 低电平触发，接线正确
  *     蜂鸣器在「LED1 灭」的阶段响  -> 高电平触发，接线正确但极性反了
  *     两个阶段都不响               -> 模块没供电 / VCC 没接 / 模块坏了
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

    /* PB12 / PB13 / PB5 输出 */
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_5;
    GPIO_Init(GPIOB, &g);

    /* PA0~PA3 输出（直接用 IO 推 DRV8833） */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOA, &g);

    /* 全部先关掉 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
    GPIO_SetBits(GPIOB, GPIO_Pin_5);
    GPIO_ResetBits(GPIOB, GPIO_Pin_12 | GPIO_Pin_13);

    while (1)
    {
        /* ---- 阶段1：LED1 亮 + 蜂鸣器引脚拉低 2s ---- */
        GPIO_SetBits(GPIOB, GPIO_Pin_12);       /* LED1 亮 */
        GPIO_ResetBits(GPIOB, GPIO_Pin_5);      /* PB5 = 低 */
        dly_ms(2000);

        /* ---- 阶段2：LED1 灭 + 蜂鸣器引脚拉高 2s ---- */
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);     /* LED1 灭 */
        GPIO_SetBits(GPIOB, GPIO_Pin_5);        /* PB5 = 高 */
        dly_ms(2000);

        /* ---- 阶段3：LED1 亮 + 左电机正转 2s ---- */
        GPIO_SetBits(GPIOB, GPIO_Pin_12);
        GPIO_SetBits(GPIOA,   GPIO_Pin_0);      /* IN1 = 1 */
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);      /* IN2 = 0 */
        dly_ms(2000);
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1);

        /* ---- 阶段4：LED1 亮 + 右电机正转 2s ---- */
        GPIO_SetBits(GPIOA,   GPIO_Pin_2);      /* IN3 = 1 */
        GPIO_ResetBits(GPIOA, GPIO_Pin_3);      /* IN4 = 0 */
        dly_ms(2000);
        GPIO_ResetBits(GPIOA, GPIO_Pin_2 | GPIO_Pin_3);

        /* 全灭 1s，作为一轮的分隔 */
        GPIO_ResetBits(GPIOB, GPIO_Pin_12 | GPIO_Pin_13);
        dly_ms(1000);
    }
}
