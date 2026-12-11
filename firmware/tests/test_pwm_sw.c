/**
  ******************************************************************************
  * @file    test_pwm_sw.c
  * @brief   软件 PWM 版电机测试 —— 完全不用 TIM2，只用普通 GPIO 翻转
  *
  *   【为什么需要这个程序】
  *     test_static.c      : 普通 GPIO 恒高   -> 两个电机都转（已确认）
  *     test_pwm_bridge.c  : TIM2 硬件 PWM    -> 只有左电机转（已确认）
  *
  *     两者唯一的差别是「电平由谁产生」。
  *     本程序用软件翻转产生 60% 的 PWM，绕开定时器：
  *       · 如果两个电机都转 -> 硬件（含 DRV8833 两路、两个电机、全部接线）100% 正常，
  *                             问题在 TIM2_CH3 的配置
  *       · 如果还是只有左电机转 -> 右路硬件有问题（PA2 走线 / IN3 / OUT3-OUT4 / 右电机）
  *
  *   【现象】
  *     · LED1 闪 3 下提示开始
  *     · 两个电机同时以 60% 占空比正转，速度与 TIM2 版本接近
  *     · LED2 每 2 秒翻转一次，作为“程序还在跑”的提示
  *
  *   【编译说明】
 *     Keil armcc 默认 C90，for 的括号里不能声明变量（C99 才允许），
 *     所以本文件的循环变量 n 在函数开头声明。若你改了 C99 模式可忽略。
 *
 *   用法：整体替换 main.c 编译下载，不需要其它文件。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

/* PA0=IN1  PA1=IN2  PA2=IN3  PA3=IN4 */
#define IN1_SET()   (GPIOA->BSRR = GPIO_BSRR_BS0)
#define IN1_CLR()   (GPIOA->BRR  = GPIO_BRR_BR0)
#define IN2_SET()   (GPIOA->BSRR = GPIO_BSRR_BS1)
#define IN2_CLR()   (GPIOA->BRR  = GPIO_BRR_BR1)
#define IN3_SET()   (GPIOA->BSRR = GPIO_BSRR_BS2)
#define IN3_CLR()   (GPIOA->BRR  = GPIO_BRR_BR2)
#define IN4_SET()   (GPIOA->BSRR = GPIO_BSRR_BS3)
#define IN4_CLR()   (GPIOA->BRR  = GPIO_BRR_BR3)

#define LED1_ON()   GPIO_SetBits(GPIOB,   GPIO_Pin_12)
#define LED1_OFF()  GPIO_ResetBits(GPIOB, GPIO_Pin_12)
#define LED2_ON()   GPIO_SetBits(GPIOB,   GPIO_Pin_13)
#define LED2_OFF()  GPIO_ResetBits(GPIOB, GPIO_Pin_13)

/* 软件 PWM 的循环计数（72 MHz 下约 12 kHz，对电机足够） */
#define CNT_ON      750
#define CNT_OFF     500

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
    uint8_t  i;
    uint32_t loops = 0U;
    volatile int n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* PA0~PA3 普通推挽输出 */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* LED */
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    /* 上电先全部拉低 = 滑行，安全 */
    IN1_CLR(); IN2_CLR(); IN3_CLR(); IN4_CLR();
    LED1_OFF(); LED2_OFF();

    /* 开机提示：闪 3 下 */
    for (i = 0; i < 3U; i++)
    {
        LED1_ON();  dly_ms(150);
        LED1_OFF(); dly_ms(150);
    }
    dly_ms(400);

    /* 固定方向：IN1/IN3 给 PWM，IN2/IN4 恒低 -> 两轮正转 */
    IN2_CLR();
    IN4_CLR();

    for (;;)
    {
        /* ---------- 导通段：IN1 = 1，IN3 = 1 ---------- */
        IN1_SET();
        IN3_SET();
        for (n = 0; n < CNT_ON; n++)
        {
        }

        /* ---------- 关断段：IN1 = 0，IN3 = 0 ---------- */
        IN1_CLR();
        IN3_CLR();
        for (n = 0; n < CNT_OFF; n++)
        {
        }

        /* 每约 2 秒翻一次 LED2，证明程序没卡死 */
        if (++loops >= 20000U)
        {
            loops = 0U;
            if (GPIO_ReadOutputDataBit(GPIOB, GPIO_Pin_13))
                LED2_OFF();
            else
                LED2_ON();
        }
    }
}
