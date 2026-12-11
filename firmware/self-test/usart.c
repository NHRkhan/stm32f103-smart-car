/**
  ******************************************************************************
  * @file    usart.c
  * @brief   USART1 + printf 重定向（115200，PA9=TX，PA10=RX）
  * @note    工程设置里必须勾选 Target -> "Use MicroLIB"，否则 printf 用不了
  ******************************************************************************
  */

#include "bsp.h"

void USART1_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef  gpio;
    USART_InitTypeDef usart;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9 = TX，复用推挽输出 */
    gpio.GPIO_Pin   = USART1_TX_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(USART1_PORT, &gpio);

    /* PA10 = RX，浮空输入 */
    gpio.GPIO_Pin  = USART1_RX_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(USART1_PORT, &gpio);

    usart.USART_BaudRate            = baudrate;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &usart);

    USART_Cmd(USART1, ENABLE);
}

/* printf 重定向：printf 最终会一个字节一个字节调用 fputc */
int fputc(int ch, FILE *f)
{
    (void)f;
    USART_SendData(USART1, (uint8_t)ch);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
    return ch;
}
