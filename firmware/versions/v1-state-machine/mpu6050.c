/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 软件 I2C 驱动 + 零偏校准
  * @note    GYRO_CONFIG = ±2000°/s -> 16.4 LSB/(°/s)
  *          只读 Z 轴角速度时一次只取 2 字节，约 120us，可以放心放进 5ms 控制周期
  ******************************************************************************
  */

#include "bsp.h"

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
