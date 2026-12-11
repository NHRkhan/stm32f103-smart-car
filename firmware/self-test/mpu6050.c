/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 六轴姿态（软件 I2C，PB6=SCL，PB7=SDA）
  * @note    用软件 I2C 而不是硬件 I2C1：
  *          ① 不受 F103 硬件 I2C 的 BUSY 死锁问题影响
  *          ② 出问题时可以单步看清楚每一位
  *          PB6/PB7 配置成开漏输出，写 1 = 释放总线，模块自带 4.7k 上拉
  ******************************************************************************
  */

#include "bsp.h"

/* ---------------- 寄存器地址 ---------------- */
#define MPU_SMPLRT_DIV      0x19
#define MPU_CONFIG          0x1A
#define MPU_GYRO_CONFIG     0x1B
#define MPU_ACCEL_CONFIG    0x1C
#define MPU_ACCEL_XOUT_H    0x3B
#define MPU_PWR_MGMT_1      0x6B
#define MPU_WHO_AM_I        0x75

/* ---------------- 引脚操作 ---------------- */
#define SCL_H()   GPIO_SetBits(MPU_SCL_PORT,   MPU_SCL_PIN)
#define SCL_L()   GPIO_ResetBits(MPU_SCL_PORT, MPU_SCL_PIN)
#define SDA_H()   GPIO_SetBits(MPU_SDA_PORT,   MPU_SDA_PIN)
#define SDA_L()   GPIO_ResetBits(MPU_SDA_PORT, MPU_SDA_PIN)
#define SDA_IN()  GPIO_ReadInputDataBit(MPU_SDA_PORT, MPU_SDA_PIN)

/* 半周期约 1.4us，约 350kHz */
static void i2c_delay(void)
{
    volatile uint32_t i = 20;
    while (i--)
    {
    }
}

/* ---------------- 底层时序 ---------------- */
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

/* 返回 0 = 收到 ACK，1 = NACK */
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

    SDA_H();  i2c_delay();              /* 释放 SDA，等从机应答 */
    SCL_H();  i2c_delay();
    nack = SDA_IN();                    /* 0 = ACK */
    SCL_L();  i2c_delay();

    return nack;
}

static uint8_t i2c_read_byte(uint8_t ack)
{
    uint8_t i, dat = 0;

    SDA_H();                            /* 释放，准备读 */
    for (i = 0; i < 8; i++)
    {
        dat <<= 1;
        SCL_H(); i2c_delay();
        if (SDA_IN()) dat |= 0x01;
        SCL_L(); i2c_delay();
    }

    /* 发送应答：0 = ACK（还要继续读），1 = NACK（读完了） */
    if (ack) SDA_L();
    else     SDA_H();
    i2c_delay();
    SCL_H(); i2c_delay();
    SCL_L(); i2c_delay();
    SDA_H();

    return dat;
}

/* ---------------- MPU6050 读写 ---------------- */
static uint8_t mpu_write_reg(uint8_t reg, uint8_t val)
{
    i2c_start();
    if (i2c_write_byte(MPU6050_ADDR) != 0)      { i2c_stop(); return 1; }
    if (i2c_write_byte(reg) != 0)               { i2c_stop(); return 1; }
    if (i2c_write_byte(val) != 0)               { i2c_stop(); return 1; }
    i2c_stop();
    return 0;
}

static uint8_t mpu_read_regs(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;

    i2c_start();
    if (i2c_write_byte(MPU6050_ADDR) != 0)      { i2c_stop(); return 1; }
    if (i2c_write_byte(reg) != 0)               { i2c_stop(); return 1; }

    i2c_start();                                 /* 重复起始 */
    if (i2c_write_byte(MPU6050_ADDR | 0x01) != 0) { i2c_stop(); return 1; }

    for (i = 0; i < len; i++)
    {
        buf[i] = i2c_read_byte((uint8_t)(i == (len - 1) ? 0 : 1));
    }

    i2c_stop();
    return 0;
}

/* ---------------- 对外接口 ---------------- */
uint8_t MPU6050_ReadID(void)
{
    uint8_t id = 0;

    if (mpu_read_regs(MPU_WHO_AM_I, &id, 1) != 0) return 0xFF;
    return id;
}

uint8_t MPU6050_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    /* PB6/PB7 开漏输出：写 1 = 释放（靠模块上拉拉高），写 0 = 拉低 */
    gpio.GPIO_Pin   = MPU_SCL_PIN | MPU_SDA_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    SCL_H();
    SDA_H();
    delay_ms(50);                      /* 等模块上电稳定 */

    if (MPU6050_ReadID() != 0x68)      /* WHO_AM_I 应为 0x68 */
    {
        return 1;                      /* 读不到芯片：查 VCC/GND/SCL/SDA/ADO */
    }

    mpu_write_reg(MPU_PWR_MGMT_1, 0x80);   /* 软复位 */
    delay_ms(100);
    mpu_write_reg(MPU_PWR_MGMT_1, 0x01);   /* 唤醒，时钟源选 X 轴陀螺 PLL */
    delay_ms(10);

    mpu_write_reg(MPU_SMPLRT_DIV,   0x07); /* 采样率 1kHz/(1+7) = 125Hz */
    mpu_write_reg(MPU_CONFIG,       0x03); /* 数字低通 44Hz */
    mpu_write_reg(MPU_GYRO_CONFIG,  0x18); /* 陀螺量程 ±2000°/s */
    mpu_write_reg(MPU_ACCEL_CONFIG, 0x00); /* 加速度量程 ±2g */
    delay_ms(10);

    return 0;
}

uint8_t MPU6050_ReadRaw(int16_t *acc, int16_t *gyro)
{
    uint8_t buf[14];

    if (mpu_read_regs(MPU_ACCEL_XOUT_H, buf, 14) != 0) return 1;

    acc[0]  = (int16_t)((buf[0]  << 8) | buf[1]);    /* AX */
    acc[1]  = (int16_t)((buf[2]  << 8) | buf[3]);    /* AY */
    acc[2]  = (int16_t)((buf[4]  << 8) | buf[5]);    /* AZ */

    gyro[0] = (int16_t)((buf[8]  << 8) | buf[9]);    /* GX */
    gyro[1] = (int16_t)((buf[10] << 8) | buf[11]);   /* GY */
    gyro[2] = (int16_t)((buf[12] << 8) | buf[13]);   /* GZ */

    return 0;
}
