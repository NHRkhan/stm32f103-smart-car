/**
  ******************************************************************************
  * @file    motor.c
  * @brief   DRV8833 双路电机驱动（TIM2 四路 PWM，20kHz）
  * @note    PA0/PA1 = 左电机 IN1/IN2，PA2/PA3 = 右电机 IN3/IN4
  *          正转：IN1=PWM, IN2=0 ；反转：IN1=0, IN2=PWM
  *          两端都 0 = 滑行停止；两端都给 PWM = 刹车
  ******************************************************************************
  */

#include "bsp.h"

#define PWM_FULL   (MOTOR_PWM_ARR + 1)      /* 3600，对应 100% 占空比 */

static void pwm_set(uint16_t l1, uint16_t l2, uint16_t r1, uint16_t r2)
{
    TIM_SetCompare1(TIM2, l1);
    TIM_SetCompare2(TIM2, l2);
    TIM_SetCompare3(TIM2, r1);
    TIM_SetCompare4(TIM2, r2);
}

void Motor_Init(void)
{
    GPIO_InitTypeDef        gpio;
    TIM_TimeBaseInitTypeDef tim;
    TIM_OCInitTypeDef       oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2,  ENABLE);

    /* PA0~PA3 复用推挽 */
    gpio.GPIO_Pin   = MOTOR_L1_PIN | MOTOR_L2_PIN | MOTOR_R1_PIN | MOTOR_R2_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(MOTOR_PORT, &gpio);

    /* TIM2：72MHz / 3600 = 20kHz */
    tim.TIM_Prescaler     = 0;
    tim.TIM_Period        = MOTOR_PWM_ARR;
    tim.TIM_ClockDivision = TIM_CKD_DIV1;
    tim.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &tim);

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

/* 把 -1000~+1000 换算成两路互补的 CCR 值 */
static void motor_one_side(int16_t speed, uint16_t *c_a, uint16_t *c_b)
{
    uint16_t duty;
    uint32_t v;

    if (speed >  MOTOR_SPEED_MAX) speed =  MOTOR_SPEED_MAX;
    if (speed < -MOTOR_SPEED_MAX) speed = -MOTOR_SPEED_MAX;

    v = (uint32_t)((speed >= 0) ? speed : -speed);

    /* 死区补偿：只要不是 0，就至少给 MOTOR_DEADZONE，否则电机不转 */
    if (v > 0 && v < MOTOR_DEADZONE)
        v = MOTOR_DEADZONE;

    duty = (uint16_t)(v * PWM_FULL / MOTOR_SPEED_MAX);
    if (duty > PWM_FULL) duty = PWM_FULL;

    if (speed >= 0) { *c_a = duty; *c_b = 0; }
    else            { *c_a = 0;    *c_b = duty; }
}

void Motor_SetSpeed(int16_t left, int16_t right)
{
    uint16_t l1, l2, r1, r2;

    motor_one_side(left,  &l1, &l2);
    motor_one_side(right, &r1, &r2);
    pwm_set(l1, l2, r1, r2);
}

void Motor_Stop(void)
{
    pwm_set(0, 0, 0, 0);
}

void Motor_Brake(void)
{
    pwm_set(PWM_FULL, PWM_FULL, PWM_FULL, PWM_FULL);
}

/* 自检：慢速正转 → 停 → 反转 → 停，两个轮子分别测 */
void Motor_Test(void)
{
    printf("  Motor L forward...\r\n");
    Motor_SetSpeed(400, 0);  delay_ms(1200);
    Motor_Stop();            delay_ms(600);

    printf("  Motor L reverse...\r\n");
    Motor_SetSpeed(-400, 0); delay_ms(1200);
    Motor_Stop();            delay_ms(600);

    printf("  Motor R forward...\r\n");
    Motor_SetSpeed(0, 400);  delay_ms(1200);
    Motor_Stop();            delay_ms(600);

    printf("  Motor R reverse...\r\n");
    Motor_SetSpeed(0, -400); delay_ms(1200);
    Motor_Stop();            delay_ms(600);
}
