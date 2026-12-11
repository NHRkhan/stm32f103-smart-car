# 智能小车固件 · 工程搭建说明

配套 [`hardware/wiring.md`](../../hardware/wiring.md) / [`hardware/perfboard.md`](../../hardware/perfboard.md) 的完整自检固件。**先跑通自检，再写 PID。**

---

## 一、这个文件夹里有什么

| 文件 | 作用 |
|---|---|
| `main.c` | 自检主程序：LED → 蜂鸣器 → 循迹 → MPU6050 → 电机，然后循环打印数据 |
| `bsp.h` | **所有引脚定义 + 全部函数声明**。改硬件只改这一个文件 |
| `bsp.c` | 延时（SysTick 轮询，不占中断）、LED、蜂鸣器 |
| `usart.c` | USART1 115200 + printf 重定向 |
| `motor.c` | TIM2 四路 PWM（20kHz）+ 死区补偿 + 正反转 |
| `track.c` | 6 路循迹读取 |
| `mpu6050.c` | 软件 I2C + MPU6050 初始化和读数 |
| `stm32f10x_conf.h` | 标准外设库配置（只开用到的外设） |

`main.c` 里的串口输出**故意用英文**，因为 Keil 源文件编码和串口助手编码不一致时中文会全部乱码，排查起来很烦。

---

## 二、还需要从标准库里拷的文件

标准外设库 `STM32F10x_StdPeriph_Lib_V3.5.0` **不在** Keil 的芯片包里，要单独下载。

建好工程后，按下面的目录结构把文件拷进去：

```
小车工程/
├── CMSIS/
│   ├── core_cm3.c            ← Libraries/CMSIS/CM3/CoreSupport/
│   ├── core_cm3.h
│   ├── system_stm32f10x.c    ← Libraries/CMSIS/CM3/DeviceSupport/ST/STM32F10x/
│   ├── system_stm32f10x.h
│   ├── stm32f10x.h           ← 同上
│   └── startup_stm32f10x_md.s（在 startup/arm/ 下）
├── FWLIB/
│   ├── inc/                  ← Libraries/STM32F10x_StdPeriph_Driver/inc/ 整个目录
│   └── src/
│       ├── misc.c            ← 只拷这 5 个就够
│       ├── stm32f10x_gpio.c
│       ├── stm32f10x_rcc.c
│       ├── stm32f10x_tim.c
│       └── stm32f10x_usart.c
└── User/
    ├── main.c
    ├── bsp.c / bsp.h
    ├── usart.c
    ├── motor.c
    ├── track.c
    ├── mpu6050.c
    └── stm32f10x_conf.h
```

> `stm32f10x_it.c` / `stm32f10x_it.h` **不需要**——本工程不用中断，
> 启动文件里已经有弱定义的默认处理函数。以后要加中断再补进去。

---

## 三、Keil 工程设置（照着勾）

新建工程：`Project → New uVision Project`，选 **STM32F103C8**。

打开 **Options for Target**：

| 页签 | 设置 |
|---|---|
| **Target** | Xtal = **8.0 MHz**；IROM1 = `0x08000000`，Size `0x10000`；IRAM1 = `0x20000000`，Size `0x5000` |
| **Output** | 勾 **Create HEX File**；勾 **Use MicroLIB** ← **必须勾，否则 printf 没输出** |
| **C/C++** | Define 填 `STM32F10X_MD, USE_STDPERIPH_DRIVER`；Include Paths 加 `CMSIS`、`FWLIB/inc`、`User` 三个目录 |
| **Debug** | 选 **CMSIS-DAP Debugger** |

`STM32F10X_MD` 少写会报找不到 `stm32f10x.h`；`USE_STDPERIPH_DRIVER` 少写会链接失败。

---

## 四、DAP-Link 设置

**Debug 页 → 右边 Settings：**

- **Port：SW**（不要选 JTAG）
- **Max Clock：1 MHz**（杜邦线长的话降到 500kHz 更稳）
- 左边能看到 `IDCODE` 或 `ARM Cortex-M3`，说明连上了
- **Flash Download** 页：勾 `Reset and Run`，Programming Algorithm 里要有 `STM32F10x Med-density Flash`（Size 填 `0x10000`）

**如果 Keil 里看不到 DAP-Link：**

1. 换 USB 口 / 换一根**能传数据**的线（很多线只能充电）
2. 装驱动：官方 DAPLink 固件是免驱的（HID）；如果是 WinUSB 版，用 **Zadig** 把设备装成 `WinUSB` 或 `libusbK`
3. 设备管理器里确认没有黄色感叹号

**DAP-Link 的隐藏福利**：大多数 DAP-Link 带一路**虚拟串口**。把它引出的 `TX` 接到 STM32 的 **PA10**、`RX` 接到 **PA9**（交叉接），电脑上会多出一个 COM 口，开串口助手 115200 就能看到 `printf` 的内容——**不用另外买 USB-TTL**。

---

## 五、烧进去之后应该看到什么

上电（板子独立供电，或 DAP-Link 的 3.3V 供电）后串口输出：

```
========================================
   STM32F103 Smart Car - Self Test
========================================
SYSCLK = 72000000 Hz

[1] LED .............. blink x3 done
[2] Buzzer ........... beep x2 done
[3] Track sensors (wave hand / paper over them)
    S1..S6 = 0 0 0 0 0 0
    ...
[4] MPU6050 .......... OK   WHO_AM_I = 0x68
[5] Motor test: LIFT THE WHEELS UP!  start in 3s ...
    ...
=== running: TRK = track mask (bit0=S1 ... bit5=S6) ===

TRK=0x00 000000  AX=  120 AY= -340 AZ=16380 | GX=  12 GY=  -8 GZ=   4
```

逐项对照：

| 现象 | 说明 |
|---|---|
| 没有 `SYSCLK` 输出 | 串口没通：TX/RX 接反、波特率不对、没勾 MicroLIB |
| `SYSCLK` 不是 72000000 | 时钟没起来，检查 8MHz 晶振和 `system_stm32f10x.c` |
| 蜂鸣器一直响 | 引脚电平反了，或 I/O 需要配成开漏 |
| `S1..S6` 一直不变 | 传感器没供电 / 电位器没调 / 引脚接错 |
| `MPU6050 FAIL` | 依次查：VCC=3.3V、GND、SCL=PB6、SDA=PB7、ADO=GND |
| 电机不转 | **先查 DRV8833 的 EEP 有没有接 3.3V**（最常见） |
| 电机只往一个方向转 | 该路 IN 线有一根没接好 |

**静止时 `AZ` 应该接近 16384**（±2g 量程下 1g ≈ 16384），`AX/AY` 接近 0，陀螺仪三个值接近 0。这三个数对了，说明 I2C 和量程配置都正确。

---

## 六、下一步可以做什么

硬件自检全绿之后，按这个顺序往上加功能：

1. **循迹直行**：读 `Track_ReadMask()`，中间两路保持压线，左右偏了就给差速
2. **PID 巡线**：用 6 路的位置加权算出偏差 → PID → 输出差速
3. **陀螺仪直行**：用 `GZ` 积分做航向闭环，走直线不跑偏
4. **状态提示**：LED 表示状态、蜂鸣器表示报警

需要哪一段我直接给你写。
