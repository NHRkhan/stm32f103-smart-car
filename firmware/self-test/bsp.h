/**
  ******************************************************************************
  * @file    bsp.h
  * @brief   智能小车 板级支持包 —— 所有引脚定义 + 各模块函数声明
  * @note    改硬件只需要改这个文件里的引脚宏
  ******************************************************************************
  */

#ifndef __BSP_H
#define __BSP_H

#include "stm32f10x.h"
#include <stdio.h>
#include <stdlib.h>

/* ==========================================================================
 *                            引脚分配（与接线图一致）
 * ========================================================================== */

/* ---------- 电机 DRV8833：TIM2_CH1~CH4 ---------- */
#define MOTOR_PORT          GPIOA
#define MOTOR_L1_PIN        GPIO_Pin_0      /* PA0 -> IN1（左电机）*/
#define MOTOR_L2_PIN        GPIO_Pin_1      /* PA1 -> IN2 */
#define MOTOR_R1_PIN        GPIO_Pin_2      /* PA2 -> IN3（右电机）*/
#define MOTOR_R2_PIN        GPIO_Pin_3      /* PA3 -> IN4 */

#define MOTOR_PWM_ARR       3599            /* 72MHz / (3599+1) = 20kHz */
#define MOTOR_SPEED_MAX     1000            /* 速度范围 -1000 ~ +1000 */
#define MOTOR_DEADZONE      80              /* 死区补偿，小于这个占空比电机不转 */

/* ---------- LED ---------- */
#define LED1_PORT           GPIOB
#define LED1_PIN            GPIO_Pin_12     /* PB12，高电平点亮 */
#define LED2_PORT           GPIOB
#define LED2_PIN            GPIO_Pin_13     /* PB13，高电平点亮 */

/* ---------- 蜂鸣器（低电平触发） ---------- */
#define BUZZER_PORT         GPIOB
#define BUZZER_PIN          GPIO_Pin_5      /* PB5，输出低 = 鸣叫 */

/* ---------- 串口 USART1 ---------- */
#define USART1_PORT         GPIOA
#define USART1_TX_PIN       GPIO_Pin_9      /* PA9  -> DAP-Link 的 RX */
#define USART1_RX_PIN       GPIO_Pin_10     /* PA10 -> DAP-Link 的 TX */

/* ---------- MPU6050（软件 I2C） ---------- */
#define MPU_SCL_PORT        GPIOB
#define MPU_SCL_PIN         GPIO_Pin_6
#define MPU_SDA_PORT        GPIOB
#define MPU_SDA_PIN         GPIO_Pin_7
#define MPU6050_ADDR        0xD0            /* ADO 接 GND 时的 8 位写地址 */

/* ---------- 6 路循迹 ---------- */
#define TRACK_NUM           6
#define TRACK_ACTIVE_LOW    1               /* 1: 压黑线输出低；0: 压黑线输出高。实测后改这里 */

/* ==========================================================================
 *                               通用
 * ========================================================================== */
void delay_init(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);

/* ==========================================================================
 *                             LED / 蜂鸣器
 * ========================================================================== */
void LED_Init(void);
void LED1_Set(uint8_t on);
void LED2_Set(uint8_t on);
void LED_Toggle(uint8_t which);             /* which: 1 或 2 */

void Buzzer_Init(void);
void Buzzer_On(void);
void Buzzer_Off(void);
void Buzzer_Beep(uint16_t ms);              /* 响 ms 毫秒后自动关闭 */

/* ==========================================================================
 *                                串口
 * ========================================================================== */
void USART1_Init(uint32_t baudrate);        /* 常用 115200 */

/* ==========================================================================
 *                                电机
 * ========================================================================== */
void Motor_Init(void);
void Motor_SetSpeed(int16_t left, int16_t right);   /* -1000 ~ +1000，正数前进 */
void Motor_Stop(void);                      /* 滑行停止 */
void Motor_Brake(void);                     /* 刹车（两端都拉低/拉高） */
void Motor_Test(void);                      /* 自检用：正转→反转→停 */

/* ==========================================================================
 *                                循迹
 * ========================================================================== */
void    Track_Init(void);
uint8_t Track_ReadRaw(void);                /* bit0~bit5 对应 S1~S6 的原始电平 */
uint8_t Track_ReadMask(void);               /* 换算成 1 = 压到黑线 */
void    Track_Printf(void);                 /* 串口打印 "S1..S6" */

/* ==========================================================================
 *                               MPU6050
 * ========================================================================== */
uint8_t MPU6050_Init(void);                 /* 0 = 成功，其它 = 错误码 */
uint8_t MPU6050_ReadID(void);               /* 正常返回 0x68 */
uint8_t MPU6050_ReadRaw(int16_t *acc, int16_t *gyro);  /* acc[3], gyro[3] */

#endif /* __BSP_H */
