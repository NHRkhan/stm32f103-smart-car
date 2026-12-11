/**
  ******************************************************************************
  * @file    test_hw.c
  * @brief   硬件逐个验证程序（不依赖 TIM4 时基，不用定时器做 PWM）
  *
  *   用法：整体替换 main.c，编译下载。
  *   现象：LED1 闪 3 次 -> 蜂鸣器响 3 声 -> 左电机正反转 -> 右电机正反转 -> 双电机
  *
  *   电机用 GPIO 直推（IN1=3.3V、IN2=0 就是全速正转），
  *   这样可以完全排除定时器和 PWM 的影响，只看硬件通不通。
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ================= 延时：SysTick 轮询（就是流水灯 demo 里那个，已验证可用） ============ */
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

/* ================= 硬件初始化 ================= */
static void hw_init(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* LED1 PB12、LED2 PB13、蜂鸣器 PB5 —— 推挽输出 */
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_5;
    GPIO_Init(GPIOB, &g);

    /* 电机 4 根：PA0~PA3，当普通 IO 用，不做 PWM */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOA, &g);

    /* 全部先拉低 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
    GPIO_SetBits(GPIOB, GPIO_Pin_5);            /* 蜂鸣器低电平触发，先关 */
    GPIO_ResetBits(GPIOB, GPIO_Pin_12 | GPIO_Pin_13);
}

/* ================= 动作 ================= */
static void led1(int on) { if (on) GPIO_SetBits(GPIOB, GPIO_Pin_12); else GPIO_ResetBits(GPIOB, GPIO_Pin_12); }
static void led2(int on) { if (on) GPIO_SetBits(GPIOB, GPIO_Pin_13); else GPIO_ResetBits(GPIOB, GPIO_Pin_13); }

/* 蜂鸣器：低电平触发 */
static void buzzer(int on) { if (on) GPIO_ResetBits(GPIOB, GPIO_Pin_5); else GPIO_SetBits(GPIOB, GPIO_Pin_5); }

/* 左电机：dir = 1 正转，-1 反转，0 停 */
static void motor_left(int dir)
{
    if (dir > 0)      { GPIO_SetBits(GPIOA,   GPIO_Pin_0); GPIO_ResetBits(GPIOA, GPIO_Pin_1); }
    else if (dir < 0) { GPIO_ResetBits(GPIOA, GPIO_Pin_0); GPIO_SetBits(GPIOA,   GPIO_Pin_1); }
    else              { GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1); }
}

/* 右电机：dir = 1 正转，-1 反转，0 停 */
static void motor_right(int dir)
{
    if (dir > 0)      { GPIO_SetBits(GPIOA,   GPIO_Pin_2); GPIO_ResetBits(GPIOA, GPIO_Pin_3); }
    else if (dir < 0) { GPIO_ResetBits(GPIOA, GPIO_Pin_2); GPIO_SetBits(GPIOA,   GPIO_Pin_3); }
    else              { GPIO_ResetBits(GPIOA, GPIO_Pin_2 | GPIO_Pin_3); }
}

int main(void)
{
    uint8_t i;

    hw_init();

    while (1)
    {
        /* ---- 1. LED 闪 3 次（证明程序在跑）---- */
        for (i = 0; i < 3; i++)
        {
            led1(1); led2(0); dly_ms(300);
            led1(0); led2(1); dly_ms(300);
        }
        led1(0); led2(0);
        dly_ms(500);

        /* ---- 2. 蜂鸣器响 3 声（每声 300ms，间隔 700ms，很容易听出来）---- */
        for (i = 0; i < 3; i++)
        {
            buzzer(1); dly_ms(300);
            buzzer(0); dly_ms(700);
        }
        dly_ms(500);

        /* ---- 3. 左电机：正转 1.5s -> 停 -> 反转 1.5s -> 停 ---- */
        motor_left(1);   dly_ms(1500);
        motor_left(0);   dly_ms(600);
        motor_left(-1);  dly_ms(1500);
        motor_left(0);   dly_ms(600);

        /* ---- 4. 右电机：正转 1.5s -> 停 -> 反转 1.5s -> 停 ---- */
        motor_right(1);  dly_ms(1500);
        motor_right(0);  dly_ms(600);
        motor_right(-1); dly_ms(1500);
        motor_right(0);  dly_ms(600);

        /* ---- 5. 两个一起前进 2s ---- */
        motor_left(1); motor_right(1); dly_ms(2000);
        motor_left(0); motor_right(0);

        dly_ms(2000);
    }
}
