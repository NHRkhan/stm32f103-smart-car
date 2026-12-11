/**
  ******************************************************************************
  * @file    test_pwm.c
  * @brief   TIM2 四路 PWM 测试：不管传感器、不管状态机，上电就以 50% 占空比正转
  *
  *   用法：整体替换 main.c，编译下载。
  *   现象：LED 慢闪，两个电机应该以一半速度一直正转。
  *
  *   结果判断：
  *     电机转  -> TIM2 PWM 完全正常，主程序不转的原因在「逻辑」不在「硬件」
  *     电机不转 -> TIM2 或 GPIO 复用配置有问题，继续查这里
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_tim.h"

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
    GPIO_InitTypeDef        g;
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef       oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* ---- PA0~PA3 复用推挽（TIM2_CH1~CH4）---- */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* ---- PB12 LED ---- */
    g.GPIO_Pin  = GPIO_Pin_12;
    g.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOB, &g);

    /* ---- TIM2：72MHz / (3599+1) = 20kHz ---- */
    t.TIM_Prescaler     = 0;
    t.TIM_Period        = 3599;
    t.TIM_ClockDivision = TIM_CKD_DIV1;
    t.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &t);

    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_Pulse       = 1800;              /* 50% 占空比 */

    TIM_OC1Init(TIM2, &oc);
    TIM_OC2Init(TIM2, &oc);
    TIM_OC3Init(TIM2, &oc);
    TIM_OC4Init(TIM2, &oc);

    TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC4PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM2, ENABLE);

    /* 左：IN1=50%, IN2=0 -> 正转
       右：IN3=50%, IN4=0 -> 正转 */
    TIM_SetCompare1(TIM2, 1800);
    TIM_SetCompare2(TIM2, 0);
    TIM_SetCompare3(TIM2, 1800);
    TIM_SetCompare4(TIM2, 0);

    TIM_Cmd(TIM2, ENABLE);

    while (1)
    {
        GPIO_SetBits(GPIOB,   GPIO_Pin_12);
        dly_ms(300);
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);
        dly_ms(300);
    }
}
