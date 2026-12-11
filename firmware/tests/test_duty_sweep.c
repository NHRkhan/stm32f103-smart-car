/**
  ******************************************************************************
  * @file    test_duty_sweep.c
  * @brief   占空比扫描测试 —— 找出「右电机在哪一档占空比下开始转」
  *
  *   【背景】
  *     test_static（恒定 100%）   -> 两个电机都转
  *     test_pwm_bridge（60% PWM） -> 只有左电机转
  *     test_pwm_sw（60% 软件PWM） -> 只有左电机转
  *     结论：信号与驱动都是好的，差别只在占空比。
  *
  *   【本程序做什么】
  *     用软件 PWM 依次输出 100% -> 85% -> 70% -> 55% -> 40%，每档持续约 2 秒，
  *     然后循环。LED1 闪烁次数表示当前档位：
  *       闪 1 下 = 100%
  *       闪 2 下 = 85%
  *       闪 3 下 = 70%
  *       闪 4 下 = 55%
  *       闪 5 下 = 40%
  *
  *   【怎么用】
  *     1. 先把车拿起来，让两个轮子悬空，看右轮在哪一档转起来（记下档位）
  *     2. 再把车放地上重复一次，看右轮在哪一档转起来
  *     两次数值一样 -> 纯电机特性问题
  *     悬空能转、落地不转 -> 机械负载/摩擦问题
  *
  *   用法：整体替换 main.c 编译下载。Keil C90，循环变量已放在函数开头。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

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

#define LEVELS      5U
#define PERIODS     30000UL        /* 每档持续约 2 秒 */

/* 导通 / 关断 的循环计数（两者之和固定，保证频率一致） */
static const uint16_t s_on [LEVELS] = { 1000U,  850U,  700U,  550U,  400U };
static const uint16_t s_off[LEVELS] = {    0U,  150U,  300U,  450U,  600U };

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
    uint8_t  lv;
    uint32_t p;
    volatile int n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin   = GPIO_Pin_12;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    IN1_CLR(); IN3_CLR();
    IN2_CLR(); IN4_CLR();      /* IN2 / IN4 恒低 -> 正转 */
    LED1_OFF();

    dly_ms(500);

    for (;;)
    {
        for (lv = 0U; lv < LEVELS; lv++)
        {
            /* 用 LED 闪 (lv+1) 下报出当前档位 */
            for (i = 0U; i <= lv; i++)
            {
                LED1_ON();  dly_ms(120);
                LED1_OFF(); dly_ms(120);
            }
            dly_ms(400);

            /* 该档位持续约 2 秒 */
            for (p = 0U; p < PERIODS; p++)
            {
                IN1_SET();
                IN3_SET();
                for (n = 0; n < (int)s_on[lv]; n++)
                {
                }

                if (s_off[lv] > 0U)
                {
                    IN1_CLR();
                    IN3_CLR();
                    for (n = 0; n < (int)s_off[lv]; n++)
                    {
                    }
                }
            }

            /* 档位之间停一下，方便看清 */
            IN1_CLR();
            IN3_CLR();
            dly_ms(600);
        }
    }
}
