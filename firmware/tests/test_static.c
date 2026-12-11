/**
  ******************************************************************************
  * @file    test_static.c
  * @brief   静态输出测试：把两个电机通道固定成「正转」，然后用万用表慢慢量
  *
  *   用法：整体替换 main.c，编译下载。
  *   现象：PB12 的 LED 慢闪（表示程序活着），电机应该一直转。
  *
  *   这时万用表读数才有意义（主程序里是 20kHz PWM，万用表读的是平均值，不准）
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

    /* PA0~PA3：驱动 DRV8833 */
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOA, &g);

    /* PB12：LED */
    g.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOB, &g);

    /* ===== 关键：把两个通道固定成正转 =====
         DRV8833 真值表：
           IN1=1, IN2=0  -> 正转（OUT1 高，OUT2 低）
           IN1=0, IN2=1  -> 反转
           IN1=1, IN2=1  -> 刹车（两端都拉低）
           IN1=0, IN2=0  -> 滑行（高阻！电机两端是悬空电压，不是 0V）   */
    GPIO_SetBits(GPIOA,   GPIO_Pin_0);        /* IN1 = 1 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_1);        /* IN2 = 0 */
    GPIO_SetBits(GPIOA,   GPIO_Pin_2);        /* IN3 = 1 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_3);        /* IN4 = 0 */

    while (1)
    {
        /* LED 慢闪，证明程序在跑、并且 PA0/PA2 一直保持高电平 */
        GPIO_SetBits(GPIOB,   GPIO_Pin_12);
        dly_ms(300);
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);
        dly_ms(300);
    }
}
