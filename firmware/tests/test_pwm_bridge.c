/**
  ******************************************************************************
  * @file    test_pwm_bridge.c
  * @brief   判定「PWM 通路」是否正常的专用测试程序
  *
  *   【这个程序要证明什么】
  *     test_static.c 用的是「普通 GPIO 拉高」，只证明了直流通路。
  *     本程序走的是 TIM2 硬件 PWM -> DRV8833 -> 电机 这条完整通路，
  *     也就是主程序实际使用的那条通路。
  *
  *   【现象】
  *     · 上电 LED1 闪 1 下（提示程序在跑）
  *     · 两个电机以 60% 占空比持续正转，同时 LED2 常亮
  *     · 每 5 秒 LED2 灭 0.5 秒，作为节拍提示（电机不停）
  *
  *   【判读】
  *     电机转 -> PWM 通路完全正常，队友代码里不转的原因只可能在
  *                ① 占空比太低（低于 50% 起转阈值）
  *                ② TIM2 没使能 / 通道没使能
  *                ③ 引脚用错
  *                ④ 控制逻辑把输出置 0（状态机卡住）
  *     电机不转 -> 才是 PWM 通路的问题，此时再查硬件
  *
  *   用法：整体替换工程里的 main.c 编译下载，不需要其它文件。
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ---------------------------------------------------------------------------
 * 注意：很多工程的 stm32f10x_conf.h 里没有打开 stm32f10x_tim.h，
 *       会导致 TIM_TimeBaseInitTypeDef / TIM_Cmd 等全部报“未定义”。
 *       这里手动包含，不改动 conf.h，直接就能编译通过。
 * ------------------------------------------------------------------------- */
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_tim.h"

#define PWM_FULL   3600U        /* ARR + 1 */
#define DUTY_PCT   60U          /* 60 %：高于 TT 电机约 50 % 的起转阈值 */

#define LED1_ON()   GPIO_SetBits(GPIOB,   GPIO_Pin_12)
#define LED1_OFF()  GPIO_ResetBits(GPIOB, GPIO_Pin_12)
#define LED2_ON()   GPIO_SetBits(GPIOB,   GPIO_Pin_13)
#define LED2_OFF()  GPIO_ResetBits(GPIOB, GPIO_Pin_13)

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
    TIM_TimeBaseInitTypeDef tb;
    TIM_OCInitTypeDef       oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* ---- PA0~PA3 -> TIM2_CH1~CH4 复用推挽 ---- */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* ---- LED ---- */
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);
    LED1_OFF();
    LED2_OFF();

    /* ---- TIM2：20 kHz ---- */
    tb.TIM_Prescaler         = 0;
    tb.TIM_Period            = PWM_FULL - 1U;
    tb.TIM_ClockDivision     = TIM_CKD_DIV1;
    tb.TIM_CounterMode       = TIM_CounterMode_Up;
    tb.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM2, &tb);

    /* ---- 四通道 PWM1 模式 ---- */
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_Pulse       = PWM_FULL * DUTY_PCT / 100U;

    TIM_OC1Init(TIM2, &oc);     /* PA0 -> IN1 (左电机) */
    TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);

    TIM_OC2Init(TIM2, &oc);     /* PA1 -> IN2 */
    TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);

    TIM_OC3Init(TIM2, &oc);     /* PA2 -> IN3 (右电机) */
    TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);

    TIM_OC4Init(TIM2, &oc);     /* PA3 -> IN4 */
    TIM_OC4PreloadConfig(TIM2, TIM_OCPreload_Enable);

    /* ---- 关键：真正让 IN2 / IN4 保持低电平，形成正转 ---- */
    TIM_SetCompare2(TIM2, 0U);  /* IN2 = 0 */
    TIM_SetCompare4(TIM2, 0U);  /* IN4 = 0 */

    TIM_ARRPreloadConfig(TIM2, ENABLE);
    TIM_Cmd(TIM2, ENABLE);      /* <-- 少这一句，PWM 一个脉冲都不出 */

    /* 上电提示 */
    LED1_ON();
    dly_ms(200);
    LED1_OFF();
    dly_ms(300);

    while (1)
    {
        LED2_ON();
        dly_ms(5000);
        LED2_OFF();
        dly_ms(500);
    }
}
