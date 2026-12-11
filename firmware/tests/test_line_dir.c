/**
  ******************************************************************************
  * @file    test_line_dir.c
  * @brief   方向对照测试 —— 自动交替试两个驱动方向，找出哪个方向能让电机转
  *
  *   【背景】
  *     test_static     -> PA0/PA2 = 1, PA1/PA3 = 0  -> 两个电机都转
  *     test_line_static-> PA0/PA2 = 0, PA1/PA3 = 1  -> 不转
  *     两者唯一的差别就是 H 桥的两个输入谁高谁低。
  *
  *   【本程序做什么】
  *     只要传感器看到黑线，就交替执行：
  *        蜂鸣 1 声 -> 方向 A（PA0/PA2=1, PA1/PA3=0）持续 2 秒
  *        停 1 秒
  *        蜂鸣 2 声 -> 方向 B（PA0/PA2=0, PA1/PA3=1）持续 2 秒
  *        停 1 秒
  *     然后重复。
  *
  *   【判读】
  *     只有 A 能动 -> IN2/IN4 没接到 DRV8833（虚焊或断线）
  *     只有 B 能动 -> IN1/IN3 没接到
  *     两个都能动 -> 电机通路没问题，问题在主程序的逻辑
  *     两个都不动 -> 驱动芯片本身输出级损坏
  *
  *   用法：整体替换 main.c 编译下载。Keil C90。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

#define TRACK_INVERT    1

#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

/* 约 1 毫秒的延时（72 MHz 下粗调） */
static void delay_loops(uint32_t loops)
{
    volatile uint32_t i;
    for (i = 0; i < loops; i++)
    {
    }
}

static uint8_t read_mask(void)
{
    uint8_t r = 0;

    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4)) r |= 0x01;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5)) r |= 0x02;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6)) r |= 0x04;
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7)) r |= 0x08;
    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0)) r |= 0x10;

#if (TRACK_INVERT == 1)
    return (uint8_t)(~r) & 0x1F;
#else
    return r & 0x1F;
#endif
}

static void motors_all_off(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
}

/* 方向 A：IN1/IN3 高，IN2/IN4 低 */
static void drive_a(void)
{
    GPIO_SetBits(GPIOA,   GPIO_Pin_0 | GPIO_Pin_2);
    GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_3);
}

/* 方向 B：IN1/IN3 低，IN2/IN4 高 */
static void drive_b(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);
    GPIO_SetBits(GPIOA,   GPIO_Pin_1 | GPIO_Pin_3);
}

static void beep(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        BUZ_ON();   delay_loops(1500000UL);
        BUZ_OFF();  delay_loops(1500000UL);
    }
}

int main(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    g.GPIO_Pin   = GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    motors_all_off();
    BUZ_OFF();
    delay_loops(20000000UL);

    for (;;)
    {
        /* 没看到线就一直等 */
        if (read_mask() == 0U)
        {
            motors_all_off();
            delay_loops(2000000UL);
            continue;
        }

        /* ---------- 方向 A ---------- */
        beep(1);
        drive_a();
        delay_loops(36000000UL);        /* 约 2 秒 */
        motors_all_off();
        delay_loops(18000000UL);        /* 约 1 秒 */

        /* ---------- 方向 B ---------- */
        beep(2);
        drive_b();
        delay_loops(36000000UL);        /* 约 2 秒 */
        motors_all_off();
        delay_loops(18000000UL);        /* 约 1 秒 */
    }
}
