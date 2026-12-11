/**
  ******************************************************************************
  * @file    demo_led_flow.c
  * @brief   流水灯 demo —— 完全自包含，不依赖你的 delay.c / sys.c / usart.c
  * @note    用法：把本文件内容**整体复制到你的 main.c**（覆盖原内容）即可编译下载。
  *
  *          只用到 GPIO + RCC 两个外设，标准库里本来就有，不用加文件。
  *          延时用 SysTick 轮询实现，不占用中断，不会和你的 stm32f10x_it.c 冲突。
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ==========================================================================
 *                        选灯：按你手上的硬件二选一
 * ==========================================================================
 *  1 = 用板载 PC13 + 你接的 PB12、PB13，一共 3 个灯  ← 你现在的硬件，直接用这个
 *  0 = 用 PA0~PA7 八个灯（很多教程的接法，需要外接 8 个 LED + 8 个电阻）
 *
 *  ⚠️ 如果改成 0：PA0~PA7 在你的小车上被**电机 PWM 和 6 路循迹**占用了，
 *     做流水灯测试前必须先把电机、DRV8833、循迹传感器的线全部拔掉，
 *     否则 STM32 会往电机驱动里灌 PWM，电机可能乱转。
 * ========================================================================== */
#define USE_ONBOARD_3LED        1

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       active_low;      /* 1 = 低电平点亮，0 = 高电平点亮 */
} Led_t;

#if (USE_ONBOARD_3LED == 1)
static const Led_t s_led[] =
{
    { GPIOB, GPIO_Pin_12, 0 },     /* LED1：阳极接 PB12，阴极经 330Ω 到 GND */
    { GPIOB, GPIO_Pin_13, 0 },     /* LED2：同上 */
    { GPIOC, GPIO_Pin_13, 1 },     /* 板载 LED：低电平点亮 */
};
#else
static const Led_t s_led[] =
{
    { GPIOA, GPIO_Pin_0, 1 },
    { GPIOA, GPIO_Pin_1, 1 },
    { GPIOA, GPIO_Pin_2, 1 },
    { GPIOA, GPIO_Pin_3, 1 },
    { GPIOA, GPIO_Pin_4, 1 },
    { GPIOA, GPIO_Pin_5, 1 },
    { GPIOA, GPIO_Pin_6, 1 },
    { GPIOA, GPIO_Pin_7, 1 },
};
#endif

#define LED_COUNT   ((uint8_t)(sizeof(s_led) / sizeof(s_led[0])))

/* ==========================================================================
 *                              基础函数
 * ========================================================================== */

/* SysTick 轮询延时：不产生中断，不依赖任何库 */
static void demo_delay_ms(uint32_t ms)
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

/* 第 i 个灯：on = 1 亮，0 灭 */
static void led_write(uint8_t i, uint8_t on)
{
    if (on ^ s_led[i].active_low)
        GPIO_SetBits(s_led[i].port, s_led[i].pin);
    else
        GPIO_ResetBits(s_led[i].port, s_led[i].pin);
}

static void led_all(uint8_t on)
{
    uint8_t i;
    for (i = 0; i < LED_COUNT; i++)
    {
        led_write(i, on);
    }
}

static void led_init(void)
{
    GPIO_InitTypeDef gpio;
    uint8_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    for (i = 0; i < LED_COUNT; i++)
    {
        gpio.GPIO_Pin = s_led[i].pin;
        GPIO_Init(s_led[i].port, &gpio);
        led_write(i, 0);
    }
}

/* ==========================================================================
 *                              四种流水效果
 * ========================================================================== */

/* 效果 1：单向流水    ● ○ ○ → ○ ● ○ → ○ ○ ● → 循环 */
static void effect_flow(uint8_t loops, uint16_t ms)
{
    uint8_t k, i;

    for (k = 0; k < loops; k++)
    {
        for (i = 0; i < LED_COUNT; i++)
        {
            led_all(0);
            led_write(i, 1);
            demo_delay_ms(ms);
        }
    }
    led_all(0);
}

/* 效果 2：往返流水    ● ○ ○ → ○ ● ○ → ○ ○ ● → ○ ● ○ → ● ○ ○ */
static void effect_bounce(uint8_t loops, uint16_t ms)
{
    uint8_t k, i;

    for (k = 0; k < loops; k++)
    {
        for (i = 0; i < LED_COUNT; i++)          /* 从左到右 */
        {
            led_all(0);
            led_write(i, 1);
            demo_delay_ms(ms);
        }
        for (i = LED_COUNT - 1; i > 0; i--)      /* 从右回到左 */
        {
            led_all(0);
            led_write(i - 1, 1);
            demo_delay_ms(ms);
        }
    }
    led_all(0);
}

/* 效果 3：全亮全灭闪烁 */
static void effect_blink_all(uint8_t times, uint16_t ms)
{
    uint8_t k;

    for (k = 0; k < times; k++)
    {
        led_all(0);
        demo_delay_ms(ms);
        led_all(1);
        demo_delay_ms(ms);
    }
    led_all(0);
}

/* 效果 4：二进制计数（灯数够多时很好看，3 个灯就是 0~7 循环） */
static void effect_binary(uint8_t loops, uint16_t ms)
{
    uint32_t total = (uint32_t)1 << LED_COUNT;
    uint32_t n;
    uint8_t  k, i;

    for (k = 0; k < loops; k++)
    {
        for (n = 0; n < total; n++)
        {
            for (i = 0; i < LED_COUNT; i++)
            {
                led_write(i, (uint8_t)((n >> i) & 0x01));
            }
            demo_delay_ms(ms);
        }
    }
    led_all(0);
}

/* ==========================================================================
 *                                 主函数
 * ========================================================================== */
int main(void)
{
    led_init();

    /* 上电先全亮一下，确认灯和极性都对 */
    led_all(1);
    demo_delay_ms(600);
    led_all(0);
    demo_delay_ms(400);

    while (1)
    {
        effect_flow(2, 130);        /* 单向流水，2 轮，每步 130ms */
        effect_bounce(2, 100);      /* 往返流水 */
        effect_blink_all(3, 300);   /* 闪 3 下 */
        effect_binary(2, 110);      /* 二进制计数 */

        /* 想只保留一种效果，就把上面四行删掉三行 */
    }
}
