/**
  ******************************************************************************
  * @file    test_bisect.c
  * @brief   二分排查：电机无条件一直转，传感器只用来控制蜂鸣器
  *
  *   【为什么这样设计】
  *     test_static       -> 转
  *     test_line_dir     -> 不转（电平完全一样）
  *     两者差别只有：多了 PA4~PA7 / PB0 的输入配置，和一句 if (mask != 0)
  *
  *     本程序把驱动放在最前面、无条件执行，因此：
  *       · 电机转 -> 输入配置没影响输出，那么 test_line_dir 不转是因为 mask == 0
  *                   （即传感器在这套初始化下读不到东西）
  *       · 电机不转 -> 是那几行 GPIO 输入配置影响了输出，我换写法
  *
  *   【蜂鸣器就是传感器读数】
  *     长响 1 声（约 0.6 秒） -> 有传感器检测到黑线
  *     短响 2 声             -> 全部没检测到
  *
  *   ⚠️ 上电后电机立刻全速转，请把车架空或拿在手里，别放地上乱冲。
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

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t mask;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* ---------- 电机：和 test_static 完全一致的写法 ---------- */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* 立刻给方向 A，无条件，不等任何判断 */
    GPIO_SetBits(GPIOA,   GPIO_Pin_0 | GPIO_Pin_2);
    GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_3);

    /* ---------- 蜂鸣器 ---------- */
    g.GPIO_Pin   = GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);
    BUZ_OFF();

    /* ---------- 循迹输入（放在驱动之后配置） ---------- */
    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    delay_loops(5000000UL);       /* 让电机先转起来再开始叫 */

    for (;;)
    {
        mask = read_mask();

        if (mask != 0U)
        {
            /* 看到线：长响 1 声（约 0.6 秒） */
            BUZ_ON();   delay_loops(7000000UL);
            BUZ_OFF();  delay_loops(2000000UL);
        }
        else
        {
            /* 看不到：短响 2 声 */
            BUZ_ON();   delay_loops(900000UL);
            BUZ_OFF();  delay_loops(900000UL);
            BUZ_ON();   delay_loops(900000UL);
            BUZ_OFF();  delay_loops(1800000UL);
        }

        /* 一直保持方向 A，电机不停 */
        GPIO_SetBits(GPIOA,   GPIO_Pin_0 | GPIO_Pin_2);
        GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_3);
    }
}
