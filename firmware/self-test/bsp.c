/**
  ******************************************************************************
  * @file    bsp.c
  * @brief   延时 / LED / 蜂鸣器
  ******************************************************************************
  */

#include "bsp.h"

/* ==========================================================================
 *                              延时（SysTick 轮询）
 * ========================================================================== */
void delay_init(void)
{
    /* 什么都不用做：这里用 SysTick 轮询方式延时，不占用中断，
       不会和你的定时器中断、串口中断冲突。 */
    SystemCoreClockUpdate();
}

void delay_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000U);   /* 72MHz -> 每微秒 72 个 tick */

    while (ticks)
    {
        uint32_t chunk = (ticks > 0xFFFFFFU) ? 0xFFFFFFU : ticks;
        ticks -= chunk;

        SysTick->LOAD = chunk - 1U;
        SysTick->VAL  = 0U;
        SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
        {
            /* 等计数到 0 */
        }
        SysTick->CTRL = 0U;
    }
}

void delay_ms(uint32_t ms)
{
    delay_us(ms * 1000U);
}

/* ==========================================================================
 *                                  LED
 * ========================================================================== */
void LED_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    gpio.GPIO_Pin   = LED1_PIN | LED2_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    GPIO_ResetBits(LED1_PORT, LED1_PIN);
    GPIO_ResetBits(LED2_PORT, LED2_PIN);
}

void LED1_Set(uint8_t on)
{
    if (on) GPIO_SetBits(LED1_PORT, LED1_PIN);
    else    GPIO_ResetBits(LED1_PORT, LED1_PIN);
}

void LED2_Set(uint8_t on)
{
    if (on) GPIO_SetBits(LED2_PORT, LED2_PIN);
    else    GPIO_ResetBits(LED2_PORT, LED2_PIN);
}

void LED_Toggle(uint8_t which)
{
    if (which == 1)
        GPIO_WriteBit(LED1_PORT, LED1_PIN,
                      (BitAction)(1 - GPIO_ReadOutputDataBit(LED1_PORT, LED1_PIN)));
    else
        GPIO_WriteBit(LED2_PORT, LED2_PIN,
                      (BitAction)(1 - GPIO_ReadOutputDataBit(LED2_PORT, LED2_PIN)));
}

/* ==========================================================================
 *                                 蜂鸣器
 * ========================================================================== */
void Buzzer_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    gpio.GPIO_Pin   = BUZZER_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BUZZER_PORT, &gpio);

    Buzzer_Off();
}

void Buzzer_On(void)
{
    GPIO_ResetBits(BUZZER_PORT, BUZZER_PIN);    /* 低电平触发 */
}

void Buzzer_Off(void)
{
    GPIO_SetBits(BUZZER_PORT, BUZZER_PIN);
}

void Buzzer_Beep(uint16_t ms)
{
    Buzzer_On();
    delay_ms(ms);
    Buzzer_Off();
}
