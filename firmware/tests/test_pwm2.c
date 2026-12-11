/**
  ******************************************************************************
  * @file    test_pwm2.c
  * @brief   「软件 PWM」和「硬件 TIM2 PWM」对比测试
  *
  *   用法：整体替换 main.c，编译下载。看两个电机的反应 + LED。
  *
  *   循环两段，每段 3 秒：
  *     阶段 A：LED 亮  ->  用普通 GPIO 快速翻转模拟 PWM（500Hz，50%）
  *     阶段 B：LED 灭  ->  用 TIM2 硬件 PWM（20kHz，50%）
  *
  *   怎么看：
  *     A 转、B 不转  -> TIM2 / 复用功能没工作，主程序的问题就在这里
  *     A 转、B 也转  -> TIM2 正常，之前的现象是别的原因（比如程序没让它转）
  *     A 不转        -> 连普通 GPIO 翻转都不转，那就不是 PWM 的事
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_tim.h"

/* ---------------- SysTick 微秒延时 ---------------- */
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

/* ---------------- 把 PA0~PA3 配成普通输出 ---------------- */
static void pins_as_gpio(void)
{
    GPIO_InitTypeDef g;

    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
}

/* ---------------- 把 PA0~PA3 配成复用输出（交给 TIM2） ---------------- */
static void pins_as_af(void)
{
    GPIO_InitTypeDef g;

    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);
}

/* ---------------- TIM2 硬件 PWM 初始化 ---------------- */
static void tim2_pwm_init(void)
{
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef       oc;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    t.TIM_Prescaler     = 0;
    t.TIM_Period        = 3599;             /* 72MHz/3600 = 20kHz */
    t.TIM_ClockDivision = TIM_CKD_DIV1;
    t.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &t);

    /* 结构体先清零，避免未初始化字段 */
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_Pulse       = 1800;              /* 50% */

    TIM_OC1Init(TIM2, &oc);
    TIM_OC2Init(TIM2, &oc);
    TIM_OC3Init(TIM2, &oc);
    TIM_OC4Init(TIM2, &oc);

    TIM_ARRPreloadConfig(TIM2, ENABLE);

    TIM_SetCompare1(TIM2, 1800);            /* 左 IN1 = 50% */
    TIM_SetCompare2(TIM2, 0);               /* 左 IN2 = 0   */
    TIM_SetCompare3(TIM2, 1800);            /* 右 IN3 = 50% */
    TIM_SetCompare4(TIM2, 0);               /* 右 IN4 = 0   */

    TIM_Cmd(TIM2, ENABLE);
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint16_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* PB12 LED */
    g.GPIO_Pin   = GPIO_Pin_12;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    while (1)
    {
        /* ================= 阶段 A：软件 PWM，LED 亮 ================= */
        pins_as_gpio();
        GPIO_SetBits(GPIOA,   GPIO_Pin_1);      /* IN2 = 0 */
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);
        GPIO_ResetBits(GPIOA, GPIO_Pin_3);      /* IN4 = 0 */

        GPIO_SetBits(GPIOB, GPIO_Pin_12);       /* LED 亮 */

        for (i = 0; i < 3000; i++)              /* 3000 次 × 1ms = 3 秒 */
        {
            GPIO_SetBits(GPIOA,   GPIO_Pin_0 | GPIO_Pin_2);   /* IN1/IN3 高 */
            dly_us(500);
            GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);   /* IN1/IN3 低 */
            dly_us(500);
        }

        /* ================= 阶段 B：硬件 TIM2 PWM，LED 灭 ================= */
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);     /* LED 灭 */
        GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);

        pins_as_af();
        tim2_pwm_init();

        dly_ms(3000);

        TIM_Cmd(TIM2, DISABLE);
        pins_as_gpio();

        dly_ms(800);
    }
}
