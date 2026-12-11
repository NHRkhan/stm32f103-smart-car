/**
  ******************************************************************************
  * @file    main.c
  * @brief   智能小车 硬件自检程序
  * @note    上电后按顺序自检：LED -> 蜂鸣器 -> 循迹 -> MPU6050 -> 电机，
  *          然后进入循环，持续打印循迹状态和六轴原始数据。
  *          串口输出故意用英文，避免 Keil 源文件编码和串口助手编码不一致导致乱码。
  ******************************************************************************
  */

#include "bsp.h"

/* 电机自检会让轮子转起来：第一次上电建议把车架起来（轮子悬空）。
   不想测电机就把这里改成 0。 */
#define RUN_MOTOR_TEST      1

int main(void)
{
    uint8_t  i;
    uint8_t  mpu_ok = 0;
    uint8_t  id;

    delay_init();
    USART1_Init(115200);
    delay_ms(200);

    printf("\r\n\r\n");
    printf("========================================\r\n");
    printf("   STM32F103 Smart Car - Self Test\r\n");
    printf("========================================\r\n");
    printf("SYSCLK = %lu Hz\r\n\r\n", (unsigned long)SystemCoreClock);

    LED_Init();
    Buzzer_Init();
    Track_Init();
    Motor_Init();

    /* ---------------- 1. LED ---------------- */
    printf("[1] LED .............. ");
    for (i = 0; i < 3; i++)
    {
        LED1_Set(1); LED2_Set(0); delay_ms(150);
        LED1_Set(0); LED2_Set(1); delay_ms(150);
    }
    LED1_Set(0); LED2_Set(0);
    printf("blink x3 done\r\n\r\n");

    /* ---------------- 2. 蜂鸣器 ---------------- */
    printf("[2] Buzzer ........... ");
    Buzzer_Beep(80);
    delay_ms(120);
    Buzzer_Beep(80);
    printf("beep x2 done\r\n\r\n");

    /* ---------------- 3. 循迹 ---------------- */
    printf("[3] Track sensors (wave hand / paper over them)\r\n");
    for (i = 0; i < 10; i++)
    {
        printf("    ");
        Track_Printf();
        delay_ms(300);
    }
    printf("\r\n");

    /* ---------------- 4. MPU6050 ---------------- */
    printf("[4] MPU6050 .......... ");
    if (MPU6050_Init() == 0)
    {
        mpu_ok = 1;
        id = MPU6050_ReadID();
        printf("OK   WHO_AM_I = 0x%02X\r\n\r\n", id);
    }
    else
    {
        printf("FAIL (no ACK)\r\n");
        printf("    check: VCC=3.3V, GND, SCL->PB6, SDA->PB7, ADO->GND\r\n\r\n");
    }

    /* ---------------- 5. 电机 ---------------- */
#if RUN_MOTOR_TEST
    printf("[5] Motor test: LIFT THE WHEELS UP!  start in 3s ...\r\n");
    delay_ms(3000);
    Motor_Test();
    printf("    motor test done\r\n\r\n");
#endif

    /* ---------------- 循环 ---------------- */
    printf("=== running: TRK = track mask (bit0=S1 ... bit5=S6) ===\r\n\r\n");

    while (1)
    {
        uint8_t m = Track_ReadMask();
        int16_t acc[3]  = { 0, 0, 0 };
        int16_t gyro[3] = { 0, 0, 0 };

        printf("TRK=0x%02X %d%d%d%d%d%d  ", m,
               (m >> 0) & 1, (m >> 1) & 1, (m >> 2) & 1,
               (m >> 3) & 1, (m >> 4) & 1, (m >> 5) & 1);

        if (mpu_ok && MPU6050_ReadRaw(acc, gyro) == 0)
        {
            printf("AX=%6d AY=%6d AZ=%6d | GX=%6d GY=%6d GZ=%6d\r\n",
                   (int)acc[0], (int)acc[1], (int)acc[2],
                   (int)gyro[0], (int)gyro[1], (int)gyro[2]);
        }
        else
        {
            printf("IMU=none\r\n");
        }

        delay_ms(200);
    }
}
