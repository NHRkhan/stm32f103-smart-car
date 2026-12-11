/**
  ******************************************************************************
  * @file    test_dir_ab.c
  * @brief   纯方向测试：轮流试方向 A 和方向 B，看哪个能让电机转、车往哪走
  *
  *   【为什么】
  *     test_static / test_bisect 用方向 A(IN1/IN3 高) -> 电机转
  *     主程序用 MOTOR_x_SIGN=-1，实际发出的是方向 B(IN2/IN4 高) -> 不转
  *     所以必须确认方向 B 到底能不能驱动电机。
  *
  *   【现象】
  *     响 1 声 -> 方向 A 转 3 秒
  *     停 1 秒
  *     响 2 声 -> 方向 B 转 3 秒
  *     停 1 秒
  *     （无限循环）
  *
  *   【要观察三件事】
  *     1. 响 1 声时，两个轮子转不转？
  *     2. 响 2 声时，两个轮子转不转？
  *     3. 车整体往哪边走（车头方向还是车尾方向）？
  *
  *   ⚠️ 请放在空地上测（不要放在黑线上），车会来回跑。
  *
  *   用法：整体替换 main.c 编译下载。Keil C90。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

static void delay_loops(uint32_t loops)
{
    volatile uint32_t i;
    for (i = 0; i < loops; i++)
    {
    }
}

static void beep(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        BUZ_ON();   delay_loops(1200000UL);
        BUZ_OFF();  delay_loops(1200000UL);
    }
    delay_loops(1500000UL);
}

static void all_off(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3);
}

/* 方向 A：IN1/IN3 = 1，IN2/IN4 = 0 */
static void drive_a(void)
{
    GPIO_SetBits(GPIOA,   GPIO_Pin_0 | GPIO_Pin_2);
    GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_3);
}

/* 方向 B：IN1/IN3 = 0，IN2/IN4 = 1 */
static void drive_b(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_0 | GPIO_Pin_2);
    GPIO_SetBits(GPIOA,   GPIO_Pin_1 | GPIO_Pin_3);
}

int main(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin   = GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    all_off();
    BUZ_OFF();
    delay_loops(8000000UL);

    for (;;)
    {
        /* ---------- 方向 A ---------- */
        beep(1);
        drive_a();
        delay_loops(54000000UL);      /* 约 3 秒 */
        all_off();
        delay_loops(18000000UL);      /* 约 1 秒 */

        /* ---------- 方向 B ---------- */
        beep(2);
        drive_b();
        delay_loops(54000000UL);      /* 约 3 秒 */
        all_off();
        delay_loops(18000000UL);      /* 约 1 秒 */
    }
}
