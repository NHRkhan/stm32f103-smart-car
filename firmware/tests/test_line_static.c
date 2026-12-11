/**
  ******************************************************************************
  * @file    test_line_static.c
  * @brief   最小逻辑：看到黑线 -> 两个电机直接全速正转；看不到 -> 停
  *
  *   【这个程序排除了什么】
  *     没有 PID、没有状态机、没有陀螺仪、没有任何定时器 PWM。
  *     只要传感器看到线，就 100% 全速给电机。
  *
  *   【怎么判断】
  *     放在黑线上 -> 车应该立刻往前跑（一路冲到线外就停）
  *       · 车跑了  -> 传感器、走线、驱动、电机 全部正常
  *                    那么主程序不动的责任在状态机/PID/占空比
  *       · 车不跑  -> 电机指令没送到，问题在 GPIO 输出或驱动
  *
  *   【蜂鸣器】
  *     看到线时每 0.5 秒短响一下，看不到线不响
  *
  *   用法：整体替换 main.c 编译下载。Keil C90，变量都在函数开头。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

/* 传感器极性：黑线 = 低电平 = 算作 1 */
#define TRACK_INVERT    1

/* 电机方向：与主程序保持一致 */
#define ML_SIGN         (-1)
#define MR_SIGN         (-1)

#define LED1_ON()   GPIO_SetBits(GPIOB,   GPIO_Pin_12)
#define LED1_OFF()  GPIO_ResetBits(GPIOB, GPIO_Pin_12)
#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

static void dumb_delay(uint32_t loops)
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

/* fwd > 0 表示该轮向前转 */
static void set_wheel(uint8_t is_left, int8_t fwd)
{
    uint16_t in_a = is_left ? GPIO_Pin_0 : GPIO_Pin_2;   /* IN1 / IN3 */
    uint16_t in_b = is_left ? GPIO_Pin_1 : GPIO_Pin_3;   /* IN2 / IN4 */
    int8_t   dir  = is_left ? ML_SIGN : MR_SIGN;

    if (fwd == 0)
    {
        GPIO_ResetBits(GPIOA, in_a);
        GPIO_ResetBits(GPIOA, in_b);      /* 0/0 = 滑行 */
        return;
    }

    if ((fwd * dir) > 0)
    {
        GPIO_SetBits(GPIOA,   in_a);
        GPIO_ResetBits(GPIOA, in_b);
    }
    else
    {
        GPIO_ResetBits(GPIOA, in_a);
        GPIO_SetBits(GPIOA,   in_b);
    }
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t mask;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* 电机 4 脚：普通推挽输出 */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* 5 路循迹：上拉输入 */
    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    /* LED + 蜂鸣器 */
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    set_wheel(1, 0);
    set_wheel(0, 0);
    LED1_OFF();
    BUZ_OFF();

    dumb_delay(15000000UL);       /* 上电静默约 2 秒 */

    for (;;)
    {
        mask = read_mask();

        if (mask != 0U)
        {
            /* 看到黑线：两轮全速向前 */
            set_wheel(1, 1);
            set_wheel(0, 1);

            BUZ_ON();   dumb_delay(400000UL);
            BUZ_OFF();  dumb_delay(1400000UL);
        }
        else
        {
            /* 没看到线：停 */
            set_wheel(1, 0);
            set_wheel(0, 0);
            dumb_delay(200000UL);
        }
    }
}
