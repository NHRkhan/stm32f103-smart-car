/**
  ******************************************************************************
  * @file    test_track_beep.c
  * @brief   用蜂鸣器读出 5 路循迹的「当前有几路检测到黑」
  *
  *   【为什么需要这个】
  *     LED 坏了、串口没接，主程序只能靠"响几声"猜状态。
  *     本程序直接告诉你传感器到底读到了什么。
  *
  *   【现象】每 2 秒报告一次：
  *     急促短响 3 下  -> 0 路检测到黑（全白 / 传感器没反应）
  *     响 1 声         -> 1 路检测到黑（正常压线）
  *     响 2 声         -> 2 路检测到黑（跨线，正常）
  *     响 3 声         -> 3 路检测到黑（编码区，或线太宽）
  *     响 4 / 5 声     -> 4~5 路，说明输入被拉死或模块接错
  *
  *   【测试流程】
  *     1. 车悬空、远离桌面 -> 记下响几声（应该 0 路）
  *     2. 车放白纸上       -> 记下响几声（应该 0 路）
  *     3. 车放黑线上       -> 记下响几声（应该 1~2 路）
  *     4. 手指逐个遮传感器 -> 每遮住一个，声数应该 +1
  *
  *   如果第 2 步和第 3 步读数一样，说明传感器没有随黑白变化，
  *   问题在供电、接线或模块本身，不在软件。
  *
  *   用法：整体替换 main.c 编译下载。Keil C90，循环变量都在函数开头。
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

/* 极性开关：先试 0；若黑线读成 0 路、白纸读成 5 路，就改成 1 再试 */
#define TRACK_INVERT    0

#define BUZ_ON()    GPIO_ResetBits(GPIOB, GPIO_Pin_5)     /* 低电平触发 */
#define BUZ_OFF()   GPIO_SetBits(GPIOB,   GPIO_Pin_5)

static void dumb_delay(uint32_t loops)
{
    volatile uint32_t i;
    for (i = 0; i < loops; i++)
    {
    }
}

/* 读 5 路，bit0=S1(最左) ... bit4=S5(最右)，1 = 检测到黑 */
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

static uint8_t popcount5(uint8_t v)
{
    uint8_t n = 0;
    while (v)
    {
        n += (uint8_t)(v & 1U);
        v >>= 1;
    }
    return n;
}

static void beep_once(void)
{
    BUZ_ON();   dumb_delay(1800000UL);
    BUZ_OFF();  dumb_delay(1800000UL);
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t  n;
    uint8_t  i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* 5 路上拉输入 */
    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    /* 蜂鸣器 */
    g.GPIO_Pin   = GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);
    BUZ_OFF();

    dumb_delay(20000000UL);          /* 上电静默一会儿 */

    for (;;)
    {
        n = popcount5(read_mask());

        if (n == 0U)
        {
            /* 0 路：急促短响 3 下，与有检测的"响 N 声"区分开 */
            for (i = 0; i < 3U; i++)
            {
                BUZ_ON();   dumb_delay(700000UL);
                BUZ_OFF();  dumb_delay(700000UL);
            }
        }
        else
        {
            for (i = 0; i < n; i++)
            {
                beep_once();
            }
        }

        dumb_delay(30000000UL);      /* 间隔约 2 秒 */
    }
}
