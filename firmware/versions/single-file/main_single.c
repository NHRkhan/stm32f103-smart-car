/**
  ******************************************************************************
  * @file    main.c
  * @brief   G题目 寻宝小车 —— 单文件版（前向驱动 / 柔和 PID / 永不停死）
  *
  *   【本版关键改动】
  *     丢线后不再进入 FAULT 停车，而是保持低速朝最后看到的方向搜索，
  *     一旦重新捕获黑线立刻回到正常循迹。
  *     因为传感器阵列间距大于线宽，存在"空档"，停死等于弃赛。
  *
  *   【蜂鸣器】1 声 = READY（2 秒后起步），3 声 = 严重故障，不响 = 正在跑
  *
  *   【主要参数】
  *     TRACK_INVERT = 1     黑线 = 低电平
  *     FORWARD_ONLY = 1     只前进（IN2 断路）
  *     MOTOR_R_BOOST = 12   右电机补偿
  *     KP_LINE = 80  KD_LINE = 70
  ******************************************************************************
  */

#include "stm32f10x.h"
#include <stdarg.h>

/* stm32f10x_conf.h 里默认没有打开 TIM，这里手动包含，省得去改那个文件 */
#include "stm32f10x_tim.h"
#include "stm32f10x_usart.h"

/* ==========================================================================
 *                第 1 部分：引脚定义 + 函数声明
 * ========================================================================== */
/**
  ******************************************************************************
  * @file    bsp.h
  * @brief   G题 寻宝小车 —— 引脚定义 + 函数声明
  ******************************************************************************
  */


/* ---------------- 电机 DRV8833：TIM2_CH1~CH4 ---------------- */
#define MOTOR_PORT          GPIOA
#define MOTOR_L1_PIN        GPIO_Pin_0
#define MOTOR_L2_PIN        GPIO_Pin_1
#define MOTOR_R1_PIN        GPIO_Pin_2
#define MOTOR_R2_PIN        GPIO_Pin_3
#define MOTOR_PWM_ARR       3599
#define MOTOR_MAX           1000
#define MOTOR_L_SIGN        (+1)
#define MOTOR_R_SIGN        (+1)

/* 转弯方向：如果线在左边车却往右转（越修越偏），把这里改成 1 */
#define STEER_INVERT        0

/* 左右轮增益补偿：右电机若偏弱（起转占空比明显高于左边），把这里调大，
   例如 1.15 / 1.25。默认 1.00 = 不补偿。 */

/* 右轮占空比加法偏置（百分点）：右电机死区比左电机大时用这个，
#define MOTOR_R_BOOST       12

/* FORWARD_ONLY = 1: 只允许向前转。因为 IN2 断路，倒转对左轮无效，
   转向改由「内侧轮减速」实现，不依赖反转。 */
#define FORWARD_ONLY        1

/* 用蜂鸣器报告当前状态（LED 坏了时用这个判断程序卡在哪一步）
   1 = 开启；READY 响 1 声 / FAULT 响 3 声，TRACK 不响
   比赛前把这里改成 0 */
#define STATE_BEEP          1

/* ---------------- LED ---------------- */
#define LED1_PORT           GPIOB
#define LED1_PIN            GPIO_Pin_12
#define LED2_PORT           GPIOB
#define LED2_PIN            GPIO_Pin_13
#define LED_ACTIVE_HIGH     1

/* ---------------- 蜂鸣器（低电平触发） ---------------- */
#define BUZ_PORT            GPIOB
#define BUZ_PIN             GPIO_Pin_5
#define BUZ_ACTIVE_LOW      1

/* ---------------- 串口 ---------------- */
#define UART_PORT           GPIOA
#define UART_TX_PIN         GPIO_Pin_9
#define UART_RX_PIN         GPIO_Pin_10
#define UART_BAUD           115200

/* ---------------- MPU6050 软件 I2C ---------------- */
#define IMU_PORT            GPIOB
#define IMU_SCL_PIN         GPIO_Pin_6
#define IMU_SDA_PIN         GPIO_Pin_7
#define IMU_ADDR            0xD0

/* ---------------- 6 路循迹：bit0=S1(最左) ... bit5=S6(最右) ---------------- */
#define TRACK_INVERT      1

/* ---------------- 时间与时基 ---------------- */
void     BSP_Init(void);
uint32_t BSP_Micros(void);
uint32_t BSP_Millis(void);
void     BSP_DelayMs(uint32_t ms);
void     BSP_DelayUs(uint32_t us);

/* ---------------- LED / 蜂鸣器 ---------------- */
void LED_Init(void);
void LED1_Set(uint8_t on);
void LED2_Set(uint8_t on);
void Buzzer_Init(void);
void Buzzer_Set(uint8_t on);

/* ---------------- 串口（自带轻量 printf） ---------------- */
void    UART_Init(uint32_t baud);
void    UART_SendChar(char c);
void    UART_SendStr(const char *s);
void    UART_Printf(const char *fmt, ...);
uint8_t UART_HasData(void);
char    UART_GetChar(void);

/* ---------------- 电机 ---------------- */
void Motor_Init(void);
void Motor_Set(int16_t left, int16_t right);
void Motor_Stop(void);
void Motor_Brake(void);

/* ---------------- 循迹 ---------------- */
void    Track_Init(void);
uint8_t Track_ReadRaw(void);
uint8_t Track_ReadMask(void);

/* ---------------- MPU6050 ---------------- */
uint8_t IMU_Init(void);
void    IMU_Calibrate(void);
float   IMU_ReadGyroZ(void);
uint8_t IMU_ReadRaw(int16_t *ax, int16_t *ay, int16_t *az,
                    int16_t *gx, int16_t *gy, int16_t *gz);

/* ---------------- 上层应用（car.c） ---------------- */
void    Car_Init(void);
void    Car_Loop(void);
float   Car_GetYaw(void);
void    Car_SetYaw(float yaw);
float   Car_GetGz(void);
int16_t Car_GetLastError(void);


/* ==========================================================================
 *        第 2 部分：时基 / LED / 蜂鸣器 / 串口 / 电机 / 循迹
 * ========================================================================== */
/**
  ******************************************************************************
  * @file    bsp.c
  * @brief   时基 / LED / 蜂鸣器 / 串口 / 电机 / 循迹
  ******************************************************************************
  */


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


/* ==========================================================================
 *                第 3 部分：MPU6050 软件 I2C 驱动
 * ========================================================================== */
/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 软件 I2C 驱动 + 零偏校准
  * @note    GYRO_CONFIG = ±2000°/s -> 16.4 LSB/(°/s)
  *          只读 Z 轴角速度时一次只取 2 字节，约 120us，可以放心放进 5ms 控制周期
  ******************************************************************************
  */


#define MPU_SMPLRT_DIV      0x19
#define MPU_CONFIG          0x1A
#define MPU_GYRO_CONFIG     0x1B
#define MPU_ACCEL_CONFIG    0x1C
#define MPU_ACCEL_XOUT_H    0x3B
#define MPU_GYRO_ZOUT_H     0x47
#define MPU_PWR_MGMT_1      0x6B
#define MPU_WHO_AM_I        0x75

#define GYRO_LSB_PER_DPS    16.4f           /* ±2000°/s 量程 */

#define SCL_H()   GPIO_SetBits(IMU_PORT,   IMU_SCL_PIN)
#define SCL_L()   GPIO_ResetBits(IMU_PORT, IMU_SCL_PIN)
#define SDA_H()   GPIO_SetBits(IMU_PORT,   IMU_SDA_PIN)
#define SDA_L()   GPIO_ResetBits(IMU_PORT, IMU_SDA_PIN)
#define SDA_IN()  GPIO_ReadInputDataBit(IMU_PORT, IMU_SDA_PIN)

static float s_bias = 0.0f;                 /* 陀螺 Z 轴零偏（原始 LSB） */

/* ------------------------------------------------------------------ */
static void i2c_delay(void)
{
    volatile uint32_t i = 20;
    while (i--)
    {
    }
}

static void i2c_start(void)
{
    SDA_H(); i2c_delay();
    SCL_H(); i2c_delay();
    SDA_L(); i2c_delay();
    SCL_L(); i2c_delay();
}

static void i2c_stop(void)
{
    SDA_L(); i2c_delay();
    SCL_H(); i2c_delay();
    SDA_H(); i2c_delay();
}

static uint8_t i2c_write_byte(uint8_t dat)
{
    uint8_t i, nack;

    for (i = 0; i < 8; i++)
    {
        if (dat & 0x80) SDA_H();
        else            SDA_L();
        dat <<= 1;

        i2c_delay();
        SCL_H(); i2c_delay();
        SCL_L(); i2c_delay();
    }

    SDA_H(); i2c_delay();
    SCL_H(); i2c_delay();
    nack = SDA_IN();
    SCL_L(); i2c_delay();
    return nack;
}

static uint8_t i2c_read_byte(uint8_t ack)
{
    uint8_t i, dat = 0;

    SDA_H();
    for (i = 0; i < 8; i++)
    {
        dat <<= 1;
        SCL_H(); i2c_delay();
        if (SDA_IN()) dat |= 0x01;
        SCL_L(); i2c_delay();
    }

    if (ack) SDA_L();
    else     SDA_H();
    i2c_delay();
    SCL_H(); i2c_delay();
    SCL_L(); i2c_delay();
    SDA_H();

    return dat;
}

static uint8_t mpu_write(uint8_t reg, uint8_t val)
{
    i2c_start();
    if (i2c_write_byte(IMU_ADDR) != 0) { i2c_stop(); return 1; }
    if (i2c_write_byte(reg)      != 0) { i2c_stop(); return 1; }
    if (i2c_write_byte(val)      != 0) { i2c_stop(); return 1; }
    i2c_stop();
    return 0;
}

static uint8_t mpu_read(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;

    i2c_start();
    if (i2c_write_byte(IMU_ADDR) != 0)          { i2c_stop(); return 1; }
    if (i2c_write_byte(reg)      != 0)          { i2c_stop(); return 1; }

    i2c_start();
    if (i2c_write_byte(IMU_ADDR | 0x01) != 0)   { i2c_stop(); return 1; }

    for (i = 0; i < len; i++)
    {
        buf[i] = i2c_read_byte((uint8_t)(i == (uint8_t)(len - 1) ? 0 : 1));
    }
    i2c_stop();
    return 0;
}

/* ------------------------------------------------------------------ */
uint8_t IMU_Init(void)
{
    GPIO_InitTypeDef g;
    uint8_t id = 0;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin   = IMU_SCL_PIN | IMU_SDA_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_OD;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(IMU_PORT, &g);

    SCL_H(); SDA_H();
    BSP_DelayMs(60);                        /* 等模块上电稳定 */

    if (mpu_read(MPU_WHO_AM_I, &id, 1) != 0 || id != 0x68)
    {
        return 1;                           /* 读不到芯片 */
    }

    mpu_write(MPU_PWR_MGMT_1, 0x80);        /* 软复位 */
    BSP_DelayMs(100);
    mpu_write(MPU_PWR_MGMT_1, 0x01);        /* 唤醒，时钟源 = X 轴陀螺 PLL */
    BSP_DelayMs(10);

    mpu_write(MPU_SMPLRT_DIV,   0x00);      /* 1kHz 采样 */
    mpu_write(MPU_CONFIG,       0x03);      /* DLPF 44Hz，抑制电机振动噪声 */
    mpu_write(MPU_GYRO_CONFIG,  0x18);      /* ±2000°/s */
    mpu_write(MPU_ACCEL_CONFIG, 0x00);      /* ±2g */
    BSP_DelayMs(10);

    return 0;
}

/* 上电时必须让车静止，采集 0.5s 求零偏 */
void IMU_Calibrate(void)
{
    int32_t sum = 0;
    uint16_t i;
    uint8_t  b[2];
    int16_t  raw;

    for (i = 0; i < 400; i++)
    {
        if (mpu_read(MPU_GYRO_ZOUT_H, b, 2) == 0)
        {
            raw  = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
            sum += raw;
        }
        BSP_DelayMs(1);
    }
    s_bias = (float)sum / 400.0f;
}

/* 单次读 Z 轴角速度，单位 °/s，已扣除零偏 */
float IMU_ReadGyroZ(void)
{
    uint8_t b[2];

    if (mpu_read(MPU_GYRO_ZOUT_H, b, 2) != 0)
    {
        return 0.0f;
    }
    return (((int16_t)(((uint16_t)b[0] << 8) | b[1])) - s_bias) / GYRO_LSB_PER_DPS;
}

uint8_t IMU_ReadRaw(int16_t *ax, int16_t *ay, int16_t *az,
                    int16_t *gx, int16_t *gy, int16_t *gz)
{
    uint8_t b[14];

    if (mpu_read(MPU_ACCEL_XOUT_H, b, 14) != 0) return 1;

    *ax = (int16_t)(((uint16_t)b[0]  << 8) | b[1]);
    *ay = (int16_t)(((uint16_t)b[2]  << 8) | b[3]);
    *az = (int16_t)(((uint16_t)b[4]  << 8) | b[5]);
    *gx = (int16_t)(((uint16_t)b[8]  << 8) | b[9]);
    *gy = (int16_t)(((uint16_t)b[10] << 8) | b[11]);
    *gz = (int16_t)(((uint16_t)b[12] << 8) | b[13]);

    return 0;
}


/* ==========================================================================
 *         第 4 部分：核心控制（角度环 / 循迹 PID / 编码识别 / 状态机）
 * ========================================================================== */
/**
  ******************************************************************************
  * @file    car.c
  * @brief   G题 寻宝小车 —— 核心控制
  *
  *   实现的要求：
  *     (2) 角度闭环：READY 状态原地保持车头方向，被拨动后自动回正
  *     (3) 循迹：6 路 PID 跟踪 18mm 黑线，丢线时用角度环直行穿越
  *     (4) 编码识别：编码区 36mm 宽线 -> 数断点（1/2/3/4）-> 停车声光 -> 继续
  *         出口识别到 4 个断点 -> 驶入出口区 -> 4 次声光 -> 停车
  *
  *   所有阈值都在下面「参数区」，现场按串口打印的数据调
  ******************************************************************************
  */


/* ==========================================================================
 *                              参数区（现场调这里）
 * ========================================================================== */

/* ---- 速度（-1000 ~ +1000）---- */
#define SPEED_BASE          620         /* 循迹基础速度 */
#define SPEED_MIN           380         /* 误差大时降到这个速度 */
#define SPEED_TURN          420         /* 原地转向速度 */
#define SPEED_SEARCH        380         /* 丢线搜索时的转向速度 */

/* 丢线后的持续搜索速度：保证两轮都在起转门槛之上（右轮还有 12% 补偿） */
#define SEARCH_L_RIGHT      620     /* 向右找：左轮快 */
#define SEARCH_R_RIGHT      470     /*           右轮慢 */
#define SEARCH_L_LEFT       470     /* 向左找：左轮慢 */
#define SEARCH_R_LEFT       720     /*           右轮快 */
#define SPEED_EXIT          520         /* 进出口区速度 */

/* ---- 循迹 PID（单位：PWM 增量 / 传感器序号）---- */
#define KP_LINE             80.0f
#define EDGE_BOOST          1.40f       /* 只有最边上一路看到线时的转向加成 */
#define KD_LINE             70.0f
#define LINE_LOST_MS        70          /* 全白超过 70ms 判定为丢线 */
#define LINE_LOST_MAX_MS    1500        /* 丢线超过 1.5s 停车报警 */

/* ---- 角度环 ---- */
#define KP_HEAD             4.2f
#define KD_HEAD             0.45f
#define HEAD_DEADBAND       2.0f        /* 误差小于 2° 不动，防止原地抖 */

/* ---- 编码区识别 ---- */
#define CODE_WIDE_MIN       3           /* 同时 >=3 路压黑线 = 36mm 宽线 */
#define CODE_WIDE_MS        20          /* 宽线持续 20ms 才确认进入编码区 */
#define CODE_DIP_MS         6           /* 白段持续 6ms 才算一个断点 */
#define CODE_END_MS         150         /* 黑线连续 150ms 没有新断点 = 编码结束 */
#define CODE_MAX_MS         3000        /* 编码区最长 3s，超时强制结束 */
#define CODE_COOLDOWN_MS    400         /* 结束后的冷却，防止重复触发 */

/* ---- 出口 ---- */
#define EXIT_FORWARD_MS     900         /* 识别出口后继续前进的毫秒数（约 250mm）*/

/* ---- 其它 ---- */
#define CTRL_PERIOD_MS      5           /* 控制周期 */
#define READY_TIMEOUT_MS    2000        /* 上电 2 秒后自动起步 */
#define DEBUG_MS            100         /* 串口调试打印周期 */
#define CAR_DEBUG           1           /* 1: 串口打印状态，调好后可改 0 */
#define FAULT_RESTART_MS    3000        /* FAULT 停车 3 秒后自动回到 READY，方便调试 */

/* ==========================================================================
 *                              状态机
 * ========================================================================== */
typedef enum
{
    ST_CALIB = 0,       /* 上电校准陀螺零偏 */
    ST_READY,           /* 原地保持方向，等起步 */
    ST_TRACK,           /* 循迹行驶 */
    ST_RESPOND,         /* 停车 + 声光响应 */
    ST_EXIT_ENTER,      /* 驶入出口区 */
    ST_DONE,            /* 停车结束 */
    ST_FAULT            /* 长时间丢线 */
} CarState;

static CarState s_state;

/* 姿态 */
static float s_yaw;             /* 积分航向，度，逆时针为正 */
static float s_yaw_target;
static float s_gz;              /* 当前 Z 轴角速度，°/s */

/* 循迹 */
static float s_err_last;
static float s_last_err;            /* 最后一次有效的误差，丢线时朝它那边找 */
static float s_err;             /* 最近一次偏差（丢线时保持用） */
static uint32_t s_t_lost;

/* 编码识别 */
static uint8_t  s_code_active;
static uint8_t  s_code_dips;
static uint8_t  s_code_dip_cntd;
static uint32_t s_t_wide, s_t_white, s_t_black, s_t_enter, s_t_code_end;

/* 计时与调试 */
static uint32_t s_t_last_ctrl;
static uint32_t s_t_last_dbg;
static uint32_t s_t_ready;
static uint32_t s_t_fault;
static uint8_t  s_started;

/* ==========================================================================
 *                              小工具
 * ========================================================================== */
static float fabsf_local(float v)
{
    return (v < 0.0f) ? -v : v;
}

static float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t popcount6(uint8_t v)
{
    uint8_t n = 0;
    while (v)
    {
        n += (uint8_t)(v & 1U);
        v >>= 1;
    }
    return n;
}

/* ==========================================================================
 *                          循迹：把 bitmask 换成偏差
 *   返回值：-2.5(最左) ~ +2.5(最右)，ERR_LOST 表示全白
 * ========================================================================== */
#define ERR_LOST    (99.0f)

static const float s_weight[5] = { -2.0f, -1.0f, 0.0f, 1.0f, 2.0f };

static float line_error(uint8_t m)
{
    float sum = 0.0f;
    uint8_t i, n = 0;

    for (i = 0; i < 5; i++)
    {
        if (m & (uint8_t)(1U << i))
        {
            sum += s_weight[i];
            n++;
        }
    }
    if (n == 0) return ERR_LOST;
    return sum / (float)n;
}

/* ==========================================================================
 *                          编码区断点检测
 *   返回：0 = 还在检测 / 没检测；1~4 = 识别完成，点数
 * ========================================================================== */
static void code_reset(void)
{
    s_code_active  = 0;
    s_code_dips    = 0;
    s_code_dip_cntd = 0;
    s_t_wide = 0;
    s_t_white = 0;
    s_t_black = 0;
    s_t_enter = 0;
}

static uint8_t code_update(uint8_t m, uint32_t now)
{
    uint8_t n;

    /* ---------- 还没进编码区：找 36mm 宽线 ---------- */
    if (!s_code_active)
    {
        if ((now - s_t_code_end) < CODE_COOLDOWN_MS)
        {
            return 0;                       /* 冷却中 */
        }

        n = popcount6(m);
        /* 宽线：至少 3 路压黑，且中间两路必须有一路压着（排除转角误判） */
        if (n >= CODE_WIDE_MIN && (m & 0x0C))
        {
            if (s_t_wide == 0) s_t_wide = now;
            else if ((now - s_t_wide) >= CODE_WIDE_MS)
            {
                s_code_active = 1;
                s_code_dips   = 0;
                s_t_enter     = now;
                s_t_wide      = 0;
                s_t_white     = 0;
                s_t_black     = now;
                UART_Printf("[CODE] enter zone\r\n");
            }
        }
        else
        {
            s_t_wide = 0;
        }
        return 0;
    }

    /* ---------- 编码区内 ---------- */
    if (m == 0x00)
    {
        /* 全白 = 断点 */
        if (s_t_white == 0)
        {
            s_t_white = now;
            s_t_black = 0;
        }
        else if (((now - s_t_white) >= CODE_DIP_MS) && (!s_code_dip_cntd))
        {
            s_code_dips++;
            s_code_dip_cntd = 1;
        }
    }
    else
    {
        s_t_white = 0;
        s_code_dip_cntd = 0;

        if (s_t_black == 0) s_t_black = now;

        /* 黑线持续够久 = 编码结束 */
        if (((now - s_t_black) >= CODE_END_MS) && (s_code_dips > 0))
        {
            s_code_active = 0;
            s_t_code_end  = now;
            s_code_dips   = (s_code_dips > 4) ? 4 : s_code_dips;
            UART_Printf("[CODE] done, dips=%d\r\n", s_code_dips);
            return s_code_dips;
        }
    }

    /* 超时保护 */
    if ((now - s_t_enter) >= CODE_MAX_MS)
    {
        s_code_active = 0;
        s_t_code_end  = now;
        if (s_code_dips == 0) return 0;
        s_code_dips = (s_code_dips > 4) ? 4 : s_code_dips;
        UART_Printf("[CODE] timeout, dips=%d\r\n", s_code_dips);
        return s_code_dips;
    }

    return 0;
}

/* ==========================================================================
 *                              角度环
 *   u > 0 表示需要向右转（顺时针），对应左轮前进、右轮后退
 * ========================================================================== */
static float heading_out(float kp, float kd)
{
    float e = s_yaw - s_yaw_target;         /* >0：车头偏左，需要右转 */
    return kp * e + kd * s_gz;
}

static void heading_hold(void)
{
    float u = heading_out(KP_HEAD, KD_HEAD);

    if (fabsf_local(u) < HEAD_DEADBAND)
    {
        Motor_Stop();
        return;
    }
    u = clampf(u, -SPEED_TURN, SPEED_TURN);
    Motor_Set((int16_t)u, (int16_t)(-u));
}

/* ==========================================================================
 *                              动作：声光响应
 * ========================================================================== */
static void action_respond(uint8_t n)
{
    uint8_t i;

    Motor_Stop();

    for (i = 0; i < n; i++)
    {
        LED1_Set(1);
        Buzzer_Set(1);
        BSP_DelayMs(120);
        LED1_Set(0);
        Buzzer_Set(0);
        BSP_DelayMs(180);
    }

    /* 保证总停车时间 >= 1.0s */
    BSP_DelayMs(1400);
}

/* ==========================================================================
 *                              初始化
 * ========================================================================== */
static void dumb_delay(uint32_t loops)
{
    volatile uint32_t i;
    for (i = 0; i < loops; i++)
    {
    }
}

/* 用蜂鸣器报状态：不依赖 LED，也不依赖 BSP_Millis */
static void beep_n(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        Buzzer_Set(1);
        dumb_delay(2600000UL);
        Buzzer_Set(0);
        dumb_delay(2600000UL);
    }
}

void Car_Init(void)
{
    BSP_Init();             /* TIM4 时基，必须第一个 */
    LED_Init();
    Buzzer_Init();
    UART_Init(UART_BAUD);
    Motor_Init();
    Track_Init();

    BSP_DelayMs(100);
    UART_Printf("\r\n\r\n===== G-TASK TREASURE CAR =====\r\n");

    /* 上电自检 */
    LED1_Set(1); BSP_DelayMs(200); LED1_Set(0);
    Buzzer_Set(1); BSP_DelayMs(100); Buzzer_Set(0);

    if (IMU_Init() == 0)
    {
        UART_Printf("[IMU] OK\r\n");
    }
    else
    {
        UART_Printf("[IMU] FAIL - check VCC/GND/SCL/SDA/ADO\r\n");
    }

    /* 陀螺校准：此时必须静止 */
    UART_Printf("[IMU] calibrating, keep still ...\r\n");
    LED2_Set(1);
    IMU_Calibrate();
    LED2_Set(0);
    UART_Printf("[IMU] calibrated\r\n");

    s_yaw        = 0.0f;
    s_yaw_target = 0.0f;
    s_err_last   = 0.0f;
    s_last_err   = 0.0f;
    s_err        = 0.0f;
    s_t_lost     = 0;
    s_t_code_end = 0;
    s_started    = 0;
    code_reset();

    s_state        = ST_READY;
    s_t_ready      = BSP_Millis();
    s_t_last_ctrl  = BSP_Millis();
    s_t_last_dbg   = BSP_Millis();

    UART_Printf("[STATE] READY - holding heading, start in %d ms\r\n", READY_TIMEOUT_MS);
}

/* ==========================================================================
 *                              对外接口
 * ========================================================================== */
float Car_GetYaw(void)          { return s_yaw; }
void  Car_SetYaw(float y)       { s_yaw = y; }
float Car_GetGz(void)           { return s_gz;  }
int16_t Car_GetLastError(void)  { return (int16_t)(s_err * 10.0f); }

/* ==========================================================================
 *                              主循环
 * ========================================================================== */
void Car_Loop(void)
{
    uint32_t now;
    uint32_t dt_ms;
    uint8_t  mask;
    uint8_t  code;
    float    dt, err, steer, base;
    int16_t  left, right;

    now = BSP_Millis();
    if ((now - s_t_last_ctrl) < CTRL_PERIOD_MS) return;

    dt_ms = now - s_t_last_ctrl;
    s_t_last_ctrl = now;
    if (dt_ms > 50U) dt_ms = 50U;       /* 阻塞（声光响应）后保护，防止积分跳变 */
    dt = (float)dt_ms / 1000.0f;

    /* ---------- 采传感器 ---------- */
    s_gz  = IMU_ReadGyroZ();
    s_yaw += s_gz * dt;                 /* 角速度积分成角度 */
    mask   = Track_ReadMask();

    /* ---------- 串口调试 ---------- */
#if CAR_DEBUG
    if ((now - s_t_last_dbg) >= DEBUG_MS)
    {
        s_t_last_dbg = now;
        UART_Printf("st=%d mask=%x yaw=%d gz=%d err=%d\r\n",
                    (int)s_state, (unsigned)mask,
                    (int)s_yaw, (int)(s_gz * 10.0f), (int)(s_err * 10.0f));
    }
#endif

    /* ================= 状态机 ================= */
    switch (s_state)
    {
    /* ---------------- 原地保持方向（要求 2）---------------- */
    case ST_READY:
        heading_hold();

        /* 收到串口任意字符，或超时，就起步 */
        if (UART_HasData())
        {
            (void)UART_GetChar();
            s_started = 1;
        }
        if ((now - s_t_ready) > READY_TIMEOUT_MS) s_started = 1;

        if (s_started)
        {
            s_yaw_target = s_yaw;       /* 以当前车头方向作为行驶基准 */
            s_err_last   = 0.0f;
    s_last_err   = 0.0f;
            s_t_lost     = 0;
            code_reset();
            s_state = ST_TRACK;
            UART_Printf("[STATE] TRACK\r\n");
            Buzzer_Set(1); BSP_DelayMs(60); Buzzer_Set(0);
        }
        break;

    /* ---------------- 循迹行驶 ---------------- */
    case ST_TRACK:
    {
        code = code_update(mask, now);

        /* 识别到编码：1~3 = 藏宝点，4 = 出口 */
        if (code == 4)
        {
            Motor_Stop();
            s_state = ST_EXIT_ENTER;
            s_t_enter = now;
            UART_Printf("[STATE] EXIT detected, entering zone\r\n");
            break;
        }
        else if (code > 0)
        {
            Motor_Stop();
            UART_Printf("[STATE] RESPOND %d\r\n", (int)code);
            action_respond(code);
            s_t_last_ctrl = BSP_Millis();   /* 阻塞结束，重置控制节拍 */
            code_reset();
            s_t_lost = 0;
            s_err_last = 0.0f;
            s_state = ST_TRACK;
            UART_Printf("[STATE] TRACK again\r\n");
            break;
        }

        err = line_error(mask);

        if (err >= ERR_LOST)
        {
            /* 全白：断点、无循迹区、或者真的丢线 */
            if (s_code_active)
            {
                /* 编码区里的断点，正常通过，保持直行 */
                Motor_Set(SPEED_BASE, SPEED_BASE);
            }
            else
            {
                if (s_t_lost == 0) s_t_lost = now;

                if ((now - s_t_lost) < LINE_LOST_MAX_MS)
                {
                    /* 丢线：朝「最后一次看到线的方向」硬转，把线抢回来 */
                    if (s_last_err >= 0.0f)
                        Motor_Set(SPEED_BASE + SPEED_SEARCH, SPEED_BASE - SPEED_SEARCH);
                    else
                        Motor_Set(SPEED_BASE - SPEED_SEARCH, SPEED_BASE + SPEED_SEARCH);
                }
                else
                {
                    /* 传感器不稳时永不停死：保持低速朝最后方向搜索，等待重新捕获黑线 */
                    if (s_last_err >= 0.0f)
                    {
                        Motor_Set(SEARCH_L_RIGHT, SEARCH_R_RIGHT);
                    }
                    else
                    {
                        Motor_Set(SEARCH_L_LEFT, SEARCH_R_LEFT);
                    }
                }
            }
            break;
        }

        s_t_lost = 0;
        s_last_err = err;

        /* PID（D 项限幅，防止丢线后重新找到线时转向突跳）*/
        {
            float de = err - s_err_last;
            if (de >  2.0f) de =  2.0f;
            if (de < -2.0f) de = -2.0f;
            steer = KP_LINE * err + KD_LINE * de;
        }

        /* 边缘加强：只有最左(0x01)或最右(0x10)一路看到线 -> 已偏到极限，再加一把力 */
        if ((mask == 0x01) || (mask == 0x10))
        {
            steer *= EDGE_BOOST;
        }
        s_err_last = err;
        s_err      = err;

        /* 误差大时自动减速 */
        base = SPEED_BASE - fabsf_local(err) * 55.0f;
        if (base < SPEED_MIN) base = SPEED_MIN;

        left  = (int16_t)clampf(base + steer, -MOTOR_MAX, MOTOR_MAX);
        right = (int16_t)clampf(base - steer, -MOTOR_MAX, MOTOR_MAX);

        /* FORWARD_ONLY: 不允许倒转，负值一律钳到 0，转向靠内侧轮减速 */
#if (FORWARD_ONLY == 1)
        if (left  < 0) left  = 0;
        if (right < 0) right = 0;
#endif
#if (STEER_INVERT == 1)
        Motor_Set(right, left);          /* 左右交换 = 转向反相 */
#else
        Motor_Set(left, right);
#endif
        break;
    }

    /* ---------------- 驶入出口区 ---------------- */
    case ST_EXIT_ENTER:
        if ((now - s_t_enter) < EXIT_FORWARD_MS)
        {
            Motor_Set(SPEED_EXIT, SPEED_EXIT);
        }
        else
        {
            Motor_Stop();
            BSP_DelayMs(300);
            action_respond(4);
            s_t_last_ctrl = BSP_Millis();              /* 4 次声光脉冲 */
            s_state = ST_DONE;
            UART_Printf("[STATE] DONE\r\n");
        }
        break;

    /* ---------------- 结束 ---------------- */
    case ST_DONE:
        Motor_Stop();
        LED1_Set(1);
        break;

    /* ---------------- 故障 ---------------- */
    case ST_FAULT:
        Motor_Stop();
        if ((now - s_t_fault) > FAULT_RESTART_MS)   /* 调试用：超时自动重新开始 */
        {
            s_t_ready = now;
            s_started = 0;
            code_reset();
            s_state = ST_READY;
            UART_Printf("[STATE] auto restart\r\n");
        }
        if (UART_HasData())
        {
            (void)UART_GetChar();
            s_t_ready = now;
            s_started = 0;
            code_reset();
            s_state = ST_READY;
            UART_Printf("[STATE] back to READY\r\n");
        }
        break;

    case ST_CALIB:
    default:
        Motor_Stop();
        break;
    }


#if (STATE_BEEP == 1)
    /* 模式 1：READY 响 1 声，FAULT 响 3 声，TRACK 不响 */
    {
        static uint32_t s_t_beep = 0;
        if ((now - s_t_beep) >= 2000U)
        {
            s_t_beep = now;
            if (s_state == ST_READY)
            {
                beep_n(1);
            }
            else if (s_state == ST_FAULT)
            {
                beep_n(3);
            }
        }
    }
#elif (STATE_BEEP == 3)
    /* 模式 3：响几声 = 当前状态编号
         1 声 = READY（等起步）
         2 声 = TRACK（在循迹，此时车应该会走）
         4 声 = FAULT（丢线停车）
         5 声 = 其它状态 */
    {
        static uint32_t s_t_beep3 = 0;
        if ((now - s_t_beep3) >= 2500U)
        {
            s_t_beep3 = now;

            if (s_state == ST_READY)
            {
                beep_n(1);
            }
            else if (s_state == ST_TRACK)
            {
                beep_n(2);
            }
            else if (s_state == ST_FAULT)
            {
                beep_n(4);
            }
            else
            {
                beep_n(5);
            }
        }
    }
#elif (STATE_BEEP == 2)
    /* 模式 2：响几声 = 当前有几路看到黑线（0 路则急促短响 3 下） */
    {
        static uint32_t s_t_beep2 = 0;
        if ((now - s_t_beep2) >= 2000U)
        {
            uint8_t cnt = popcount6(mask);
            s_t_beep2 = now;

            if (cnt == 0U)
            {
                beep_n(3);
            }
            else
            {
                beep_n(cnt);
            }
        }
    }
#endif

    /* ---------------- 状态指示灯（不用串口也能看出程序在哪一步）---------------- */
    {
        uint8_t blink = (uint8_t)((now / 120) & 1);

        switch (s_state)
        {
        case ST_READY:                         /* 慢闪：等起步，此时不动是正常的 */
            LED1_Set((uint8_t)((now / 400) & 1));
            LED2_Set(0);
            break;

        case ST_TRACK:                         /* LED1 常亮 = 在循迹 */
            LED1_Set(1);
            LED2_Set((mask != 0) ? 1 : 0);     /* LED2 = 有没有看到黑线 */
            break;

        case ST_RESPOND:                       /* 声光响应中 */
            LED1_Set(1);
            LED2_Set(1);
            break;

        case ST_FAULT:                         /* 两个灯一起快闪 = 丢线故障停车 */
            LED1_Set(blink);
            LED2_Set(blink);
            break;

        case ST_DONE:
            LED1_Set(1);
            LED2_Set(1);
            break;

        default:
            break;
        }
    }
}


/* ==========================================================================
 *                            第 5 部分：main
 * ========================================================================== */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   G题 寻宝小车 —— 入口
  * @note    把原来工程里 main.c 的内容整体替换成这个文件即可
  ******************************************************************************
  */


int main(void)
{
    Car_Init();                 /* 时钟 / 外设 / 陀螺校准 / 进入 READY */

    while (1)
    {
        Car_Loop();             /* 5ms 一次的控制循环 */
    }
}
