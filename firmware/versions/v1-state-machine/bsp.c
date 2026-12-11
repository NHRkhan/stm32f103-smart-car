/**
  ******************************************************************************
  * @file    bsp.c
  * @brief   时基 / LED / 蜂鸣器 / 串口 / 电机 / 循迹
  ******************************************************************************
  */

#include "bsp.h"

/* ==========================================================================
 *                      时基：TIM4 自由运行 1MHz
 * ========================================================================== */
static void time_init(void)
{
    TIM_TimeBaseInitTypeDef t;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);

    t.TIM_Prescaler     = 71;           /* 72MHz / 72 = 1MHz，1 个计数 = 1us */
    t.TIM_Period        = 0xFFFF;
    t.TIM_ClockDivision = TIM_CKD_DIV1;
    t.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM4, &t);

    TIM_SetCounter(TIM4, 0);
    TIM_Cmd(TIM4, ENABLE);
}

uint32_t BSP_Micros(void)
{
    static uint32_t base = 0;
    static uint32_t last = 0;
    uint32_t now = TIM4->CNT;

    if (now < last)
    {
        base += 65536U;                 /* 16 位计数器溢出 */
    }
    last = now;
    return base + now;
}

uint32_t BSP_Millis(void)
{
    return BSP_Micros() / 1000U;
}

void BSP_DelayUs(uint32_t us)
{
    uint32_t t0 = BSP_Micros();
    while ((BSP_Micros() - t0) < us)
    {
    }
}

/* 内部循环调用 BSP_Micros，保证 65ms 一次的溢出不会漏掉 */
void BSP_DelayMs(uint32_t ms)
{
    uint32_t t0 = BSP_Millis();
    while ((BSP_Millis() - t0) < ms)
    {
    }
}

void BSP_Init(void)
{
    time_init();
}

/* ==========================================================================
 *                                LED
 * ========================================================================== */
void LED_Init(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    g.GPIO_Pin   = LED1_PIN | LED2_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &g);

    LED1_Set(0);
    LED2_Set(0);
}

void LED1_Set(uint8_t on)
{
#if (LED_ACTIVE_HIGH == 1)
    if (on) GPIO_SetBits(LED1_PORT, LED1_PIN);
    else    GPIO_ResetBits(LED1_PORT, LED1_PIN);
#else
    if (on) GPIO_ResetBits(LED1_PORT, LED1_PIN);
    else    GPIO_SetBits(LED1_PORT, LED1_PIN);
#endif
}

void LED2_Set(uint8_t on)
{
#if (LED_ACTIVE_HIGH == 1)
    if (on) GPIO_SetBits(LED2_PORT, LED2_PIN);
    else    GPIO_ResetBits(LED2_PORT, LED2_PIN);
#else
    if (on) GPIO_ResetBits(LED2_PORT, LED2_PIN);
    else    GPIO_SetBits(LED2_PORT, LED2_PIN);
#endif
}

/* ==========================================================================
 *                              蜂鸣器
 * ========================================================================== */
void Buzzer_Init(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    g.GPIO_Pin   = BUZ_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BUZ_PORT, &g);

    Buzzer_Set(0);
}

void Buzzer_Set(uint8_t on)
{
#if (BUZ_ACTIVE_LOW == 1)
    if (on) GPIO_ResetBits(BUZ_PORT, BUZ_PIN);
    else    GPIO_SetBits(BUZ_PORT, BUZ_PIN);
#else
    if (on) GPIO_SetBits(BUZ_PORT, BUZ_PIN);
    else    GPIO_ResetBits(BUZ_PORT, BUZ_PIN);
#endif
}

/* ==========================================================================
 *                                串口
 * ========================================================================== */
void UART_Init(uint32_t baud)
{
    GPIO_InitTypeDef  g;
    USART_InitTypeDef u;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    g.GPIO_Pin   = UART_TX_PIN;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(UART_PORT, &g);

    g.GPIO_Pin  = UART_RX_PIN;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(UART_PORT, &g);

    u.USART_BaudRate            = baud;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &u);
    USART_Cmd(USART1, ENABLE);
}

void UART_SendChar(char c)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(USART1, (uint8_t)c);
}

void UART_SendStr(const char *s)
{
    while (*s)
    {
        UART_SendChar(*s++);
    }
}

uint8_t UART_HasData(void)
{
    return (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == SET) ? 1 : 0;
}

char UART_GetChar(void)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == RESET)
    {
    }
    return (char)USART_ReceiveData(USART1);
}

static void print_uint(uint32_t v, uint8_t base, uint8_t upper)
{
    char buf[12];
    uint8_t n = 0;

    if (v == 0)
    {
        UART_SendChar('0');
        return;
    }
    while (v && n < sizeof(buf))
    {
        uint8_t d = (uint8_t)(v % base);
        buf[n++] = (char)(d < 10 ? ('0' + d) : ((upper ? 'A' : 'a') + d - 10));
        v /= base;
    }
    while (n)
    {
        UART_SendChar(buf[--n]);
    }
}

void UART_Printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);

    while (*fmt)
    {
        if (*fmt != '%')
        {
            UART_SendChar(*fmt++);
            continue;
        }
        fmt++;
        switch (*fmt)
        {
            case 'd':
            {
                int32_t v = va_arg(ap, int32_t);
                if (v < 0) { UART_SendChar('-'); v = -v; }
                print_uint((uint32_t)v, 10, 0);
                break;
            }
            case 'u': print_uint(va_arg(ap, uint32_t), 10, 0); break;
            case 'x': print_uint(va_arg(ap, uint32_t), 16, 0); break;
            case 'X': print_uint(va_arg(ap, uint32_t), 16, 1); break;
            case 'c': UART_SendChar((char)va_arg(ap, int));     break;
            case 's': UART_SendStr((const char *)va_arg(ap, char *)); break;
            case '%': UART_SendChar('%'); break;
            default:  UART_SendChar('%'); UART_SendChar(*fmt); break;
        }
        fmt++;
    }
    va_end(ap);
}

/* ==========================================================================
 *                                电机
 * ========================================================================== */
#define PWM_FULL    (MOTOR_PWM_ARR + 1)

static void pwm_set(uint16_t l1, uint16_t l2, uint16_t r1, uint16_t r2)
{
    TIM_SetCompare1(TIM2, l1);
    TIM_SetCompare2(TIM2, l2);
    TIM_SetCompare3(TIM2, r1);
    TIM_SetCompare4(TIM2, r2);
}

void Motor_Init(void)
{
    GPIO_InitTypeDef        g;
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef       oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2,  ENABLE);

    g.GPIO_Pin   = MOTOR_L1_PIN | MOTOR_L2_PIN | MOTOR_R1_PIN | MOTOR_R2_PIN;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(MOTOR_PORT, &g);

    t.TIM_Prescaler     = 0;
    t.TIM_Period        = MOTOR_PWM_ARR;
    t.TIM_ClockDivision = TIM_CKD_DIV1;
    t.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &t);

    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_Pulse       = 0;

    TIM_OC1Init(TIM2, &oc);
    TIM_OC2Init(TIM2, &oc);
    TIM_OC3Init(TIM2, &oc);
    TIM_OC4Init(TIM2, &oc);

    TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC4PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM2, ENABLE);

    pwm_set(0, 0, 0, 0);
    TIM_Cmd(TIM2, ENABLE);
}

/* ==========================================================================
 *                 电机输出：死区补偿 + 起步"踹一脚"
 *   实测（架空台架）：40% 占空比起不来，60% 能转  ->  起步阈值约 50%
 *   做法：
 *     1) 从静止起步时，先给 80ms 满占空比把电机踹起来
 *     2) 之后用「45% + 55%×比例」映射，保证任何非零指令都高于死区
 * ========================================================================== */
#define MOTOR_DEADZONE_DUTY   (PWM_FULL * 45U / 100U)   /* 最低有效占空比 */
#define MOTOR_KICK_MS         80U                       /* 起步踹一脚的时长 */

static int16_t  s_prev_l = 0, s_prev_r = 0;
static uint32_t s_kick_l = 0, s_kick_r = 0;

static uint16_t map_side(int16_t cmd, int16_t *prev, uint32_t *kick)
{
    uint32_t now = BSP_Millis();
    uint32_t v;
    uint16_t duty;

    if (cmd == 0)
    {
        *prev = 0;
        return 0;
    }

    v = (cmd > 0) ? (uint32_t)cmd : (uint32_t)(-cmd);
    if (v > MOTOR_MAX) v = MOTOR_MAX;

    if (*prev == 0)
    {
        *kick = now + MOTOR_KICK_MS;
    }
    *prev = cmd;

    if ((int32_t)(*kick - now) > 0)
    {
        return PWM_FULL;
    }

    duty = (uint16_t)(MOTOR_DEADZONE_DUTY
                      + (uint32_t)(v * (PWM_FULL - MOTOR_DEADZONE_DUTY) / MOTOR_MAX));
    if (duty > PWM_FULL) duty = PWM_FULL;
    return duty;
}

void Motor_Set(int16_t left, int16_t right)
{
    int16_t  l = (int16_t)(left  * MOTOR_L_SIGN);
    int16_t  r = (int16_t)(right * MOTOR_R_SIGN);

    uint16_t ld = map_side(l, &s_prev_l, &s_kick_l);
    uint16_t rd = map_side(r, &s_prev_r, &s_kick_r);

    /* 右轮占空比加法偏置：右电机死区偏大时，整体多给几个百分点 */
#if (MOTOR_R_BOOST > 0)
    if (rd > 0U)
    {
        uint32_t tmp = (uint32_t)rd + (uint32_t)PWM_FULL * MOTOR_R_BOOST / 100U;
        rd = (tmp > PWM_FULL) ? (uint16_t)PWM_FULL : (uint16_t)tmp;
    }
#endif

    pwm_set((l >= 0) ? ld : 0, (l >= 0) ? 0 : ld,
            (r >= 0) ? rd : 0, (r >= 0) ? 0 : rd);
}

void Motor_Stop(void)
{
    s_prev_l = 0;
    s_prev_r = 0;
    pwm_set(0, 0, 0, 0);
}

void Motor_Brake(void)
{
    pwm_set(PWM_FULL, PWM_FULL, PWM_FULL, PWM_FULL);
}

/* ==========================================================================
 *                                循迹
 * ========================================================================== */
void Track_Init(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin  = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_0 | GPIO_Pin_1;
    g.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &g);
}

uint8_t Track_ReadRaw(void)
{
    uint8_t v = 0;

    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4)) v |= 0x01;   /* S1 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5)) v |= 0x02;   /* S2 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6)) v |= 0x04;   /* S3 */
    if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7)) v |= 0x08;   /* S4 */
    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0)) v |= 0x10;   /* S5 */

    return v;
}

uint8_t Track_ReadMask(void)
{
    uint8_t r = Track_ReadRaw();
#if (TRACK_INVERT == 1)
    return (uint8_t)(~r) & 0x1F;   /* 5 路：bit0~bit4 */
#else
    return r & 0x1F;
#endif
}
