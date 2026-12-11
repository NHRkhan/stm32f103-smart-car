/**
  ******************************************************************************
  * @file    bsp.h
  * @brief   G题 寻宝小车 —— 引脚定义 + 函数声明
  ******************************************************************************
  */

#ifndef __BSP_H
#define __BSP_H

#include "stm32f10x.h"
#include <stdarg.h>

/* 直接包含定时器/串口头文件，这样即使 stm32f10x_conf.h 没打开也能编译 */
#include "stm32f10x_tim.h"
#include "stm32f10x_usart.h"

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

#endif