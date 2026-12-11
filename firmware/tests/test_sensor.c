/**
  ******************************************************************************
  * @file    test_sensor.c
  * @brief   5 路循迹传感器验证程序（不需要串口，靠蜂鸣器报编号）
  *
  *   用法：整体替换 main.c，编译下载。
  *
  *   现象说明：
  *     ① 全部没压线（放在白纸上）：LED 都不亮，蜂鸣器不响
  *     ② 只有一路压线：蜂鸣器响 N 声，N = 这一路的编号（1~6，从左到右）
  *        同时 LED1 亮
  *     ③ 两路以上压线：LED2 亮，蜂鸣器不响
  *
  *   怎么用：
  *     - 把车放在黑线上，看 LED1 亮不亮 → 判断极性对不对
  *     - 用手指/纸片从左到右逐个遮挡传感器，听响几声 → 验证顺序有没有接反
  *
  *   ⚠️ 如果放在白纸上 LED2 就亮（认为全黑），说明极性反了，
  *      把下面 TRACK_INVERT 改成 0
  ******************************************************************************
  */

#include "stm32f10x.h"

/* 1 = 模块压黑线输出低电平（取反后 bit=1 表示黑线） */
#define TRACK_INVERT    1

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

#define LED1_ON()    GPIO_SetBits(GPIOB,   GPIO_Pin_12)
#define LED1_OFF()   GPIO_ResetBits(GPIOB, GPIO_Pin_12)
#define LED2_ON()    GPIO_SetBits(GPIOB,   GPIO_Pin_13)
#define LED2_OFF()   GPIO_ResetBits(GPIOB, GPIO_Pin_13)
#define BUZ_ON()     GPIO_ResetBits(GPIOB, GPIO_Pin_5)     /* 低电平触发 */
#define BUZ_OFF()    GPIO_SetBits(GPIOB,   GPIO_Pin_5)

/* 读 5 路，返回 bit0=S1(最左) ... bit4=S5(最右)，1 = 压到黑线 */
static uint8_t read_mask(void)
{
    uint8_t r = 0;

    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4)) r |= 0x01;   /* S1 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5)) r |= 0x02;   /* S2 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6)) r |= 0x04;   /* S3 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7)) r |= 0x08;   /* S4 */
    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0)) r |= 0x10;   /* S5 */

#if (TRACK_INVERT == 1)
    return (uint8_t)(~r) & 0x1F;   /* 5 路 */
#else
    return r & 0x1F;
#endif
}

static uint8_t popcount(uint8_t v)
{
    uint8_t n = 0;
    while (v) { n += (uint8_t)(v & 1U); v >>= 1; }
    return n;
}

int main(void)
{
    GPIO_InitTypeDef g;
    uint8_t i, m, cnt;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* 循迹 6 路：上拉输入 */
    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0 | GPIO_Pin_1;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);

    /* LED + 蜂鸣器 */
    g.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_5;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    LED1_OFF(); LED2_OFF(); BUZ_OFF();

    /* 上电提示：LED 闪两下 */
    for (i = 0; i < 2; i++)
    {
        LED1_ON(); dly_ms(150); LED1_OFF(); dly_ms(150);
    }
    dly_ms(500);

    while (1)
    {
        m   = read_mask();
        cnt = popcount(m);

        if (cnt == 0)
        {
            /* 全白：什么都不亮 */
            LED1_OFF();
            LED2_OFF();
            dly_ms(200);
        }
        else if (cnt == 1)
        {
            /* 只有一路：响 N 声，N = 编号 */
            uint8_t n = 0;
            for (i = 0; i < 5; i++)
            {
                if (m & (uint8_t)(1U << i)) { n = (uint8_t)(i + 1); break; }
            }

            LED1_ON();
            LED2_OFF();
            dly_ms(200);

            for (i = 0; i < n; i++)
            {
                BUZ_ON();  dly_ms(120);
                BUZ_OFF(); dly_ms(180);
            }
            dly_ms(600);
        }
        else
        {
            /* 多路同时压线 */
            LED1_ON();
            LED2_ON();
            dly_ms(200);
        }
    }
}
