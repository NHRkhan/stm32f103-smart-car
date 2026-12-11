/**
  ******************************************************************************
  * @file    track.c
  * @brief   6 路红外循迹读取（S1~S6 -> PA4/PA5/PA6/PA7/PB0/PB1）
  ******************************************************************************
  */

#include "bsp.h"

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} TrackPin_t;

/* 顺序：S1（最左）~ S6（最右） */
static const TrackPin_t s_track[TRACK_NUM] =
{
    { GPIOA, GPIO_Pin_4 },   /* S1 */
    { GPIOA, GPIO_Pin_5 },   /* S2 */
    { GPIOA, GPIO_Pin_6 },   /* S3 */
    { GPIOA, GPIO_Pin_7 },   /* S4 */
    { GPIOB, GPIO_Pin_0 },   /* S5 */
    { GPIOB, GPIO_Pin_1 },   /* S6 */
};

void Track_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* 4 路在 GPIOA */
    gpio.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_IPU;         /* 上拉输入：传感器没插时读到高电平，状态确定 */
    GPIO_Init(GPIOA, &gpio);

    /* 2 路在 GPIOB */
    gpio.GPIO_Pin  = GPIO_Pin_0 | GPIO_Pin_1;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &gpio);
}

uint8_t Track_ReadRaw(void)
{
    uint8_t v = 0;
    uint8_t i;

    for (i = 0; i < TRACK_NUM; i++)
    {
        if (GPIO_ReadInputDataBit(s_track[i].port, s_track[i].pin))
            v |= (uint8_t)(1U << i);
    }
    return v;
}

/* bit=1 表示该路压到了黑线 */
uint8_t Track_ReadMask(void)
{
    uint8_t raw = Track_ReadRaw();
#if (TRACK_ACTIVE_LOW == 1)
    return (uint8_t)(~raw) & 0x3F;
#else
    return raw & 0x3F;
#endif
}

/* 串口打印，例：  S1..S6 = 0 0 1 1 0 0
   （1 = 压黑线） */
void Track_Printf(void)
{
    uint8_t m = Track_ReadMask();
    uint8_t i;

    printf("S1..S6 = ");
    for (i = 0; i < TRACK_NUM; i++)
    {
        printf("%d ", (m >> i) & 0x01);
    }
    printf("\r\n");
}
