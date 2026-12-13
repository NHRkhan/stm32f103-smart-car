# STM32F103 智能寻宝小车（自远杯 G 题）

> 电子科技大学“自远杯”电子设计竞赛 · 寻宝小车（G 题）  
> **状态：烧毁前小车可以正常运行；测评前关键器件烧毁，未参加正式测评。** 这不是获奖项目，是一份保留了完整版本链和失败复盘的工程记录。
>
> **AI 协作说明**：固件框架、接线图/布局图和文档初稿由 AI 辅助；我负责硬件方案、器件选型、接线与洞洞板焊接、调试、测试和部分代码修改。具体边界见 [`docs/ai-collaboration.md`](docs/ai-collaboration.md)。

![接线图](hardware/wiring.png)

## 1. 项目概览

| 项目 | 内容 |
|---|---|
| 题目 | 电子科技大学“自远杯”电子设计竞赛 · 寻宝小车（G 题） |
| 主控 | STM32F103C8T6（Blue Pill），Keil + STM32F10x 标准外设库 |
| 驱动 | DRV8833 双路电机驱动，TT 黄色减速电机 |
| 传感器 | 6 路红外反射循迹（板载 74HC14 整形）、MPU6050（软件 I2C） |
| 人机交互 | LED、蜂鸣器、USART1 115200 调试输出 |
| 电源 | 4×AA（6V）：电机直接 6V；MCU/传感器经升降压 5V + 3.3V |
| 题目目标 | 角度闭环、循迹/90° 弯/T 口、编码断点识别、声光提示、60s 内完成 |
| 实际状态 | 烧毁前整机可正常运行；关键器件烧毁后未参加测评，未修复 |

## 2. 硬件设计

完整接线、引脚定义、电源树、物料清单和调试顺序在：

- [`hardware/wiring.md`](hardware/wiring.md) — 接线说明 + 引脚 + 电源方案 + 调试检查表
- [`hardware/perfboard.md`](hardware/perfboard.md) — 洞洞板布局与焊接顺序
- [`hardware/wiring.png`](hardware/wiring.png) — 接线图
- [`hardware/perfboard.png`](hardware/perfboard.png) — 洞洞板布局图
- [`hardware/smartcar-schematic.jpg`](hardware/smartcar-schematic.jpg) — 整机原理图
- [`hardware/smartcar-pcb.jpg`](hardware/smartcar-pcb.jpg) — PCB 设计图（嘉立创 EDA）

### 几个关键决定

1. **电机和 MCU 分开供电。** 电机直接吃 6V，MCU/传感器走升降压 5V；电机启停时 6V 会掉压、出毛刺，直接供单片机很容易复位。
2. **不用 MP1584 配 4×AA。** MP1584 标称输入 7–28V，4 节 AA 满电也只有 6.5V，带负载更低；必须用 3–15V 输入的升降压模块，或者应急用 1N5819 从 6V 降到 5V（5V 母线上不能挂其他 5V 模块）。
3. **DRV8833 的 VCC 旁边必须有 470µF。** 电机是感性负载，启动/堵转电流是稳态的 3–5 倍；没有这颗电容，单片机复位、MPU6050 数据乱跳、循迹误判会一起出现。
4. **1N5819 防反接。** 面包板和洞洞板阶段接反一次电池就够烧整套板子；这颗二极管是保险。
5. **MPU6050 的 VCC 旁并 0.1µF，电机引线根部并 0.1µF。** 电刷噪声是传导+辐射的，板子换洞洞板不会消失。

## 3. 固件结构

```text
firmware/
├─ self-test/                 # 硬件自检：先跑通自检，再写控制
├─ versions/                  # 整机/备选版本，按调试过程保留
│  ├─ v1-state-machine/       # 完整模块化 G 题状态机（main.c + bsp.c + car.c）
│  ├─ single-file/            # 单文件完整逻辑，便于对照/移植
│  ├─ v2-software-pwm/        # 软件 PWM 版本（右电机 85% 起转）
│  └─ v3-bangbang/            # 最终简化版：静态 GPIO + 最简循迹
└─ tests/                     # 分项测试程序，不是主程序
```

### 版本说明（重要）

| 版本 | 原文件 | 说明 |
|---|---|---|
| v1-state-machine | `main.c` + `bsp.c` + `car.c` + `mpu6050.c` | 完整 G 题状态机：角度环、循迹 PID、编码断点识别、声光响应。保留用于对照。 |
| single-file | `main_single.c` | 把上述逻辑合成一个文件，便于快速改参/移植；代码较长。 |
| v2-software-pwm | `main_soft.c` | 不用 TIM2 硬件 PWM，改用 50Hz 软件 PWM；注释记录了“右电机要 85% 才起转”的实测阈值。 |
| v3-bangbang | `main_bangbang.c` | **最终简化版**：只用静态 GPIO，不依赖 TIM2/PID；注释写明静态电平组合被反复验证。按文件修改时间和现有材料，这是烧毁前最后使用的版本。 |

> 说明：v1 的完整状态机并不等于“最后跑通的版本”。当时为了排查电机/TIM2 通路，逐步退到软件 PWM 和静态 GPIO；仓库保留了这条版本链，没有把最终简化版伪装成一开始就设计好的方案。逐文件的入口/依赖核对见 [`docs/code-map.md`](docs/code-map.md)。

## 4. 自检与构建

先看 [`firmware/self-test/README.md`](firmware/self-test/README.md)：

1. 建 Keil 工程：STM32F103C8，`STM32F10X_MD, USE_STDPERIPH_DRIVER`，勾 `Use MicroLIB`；
2. 加 `CMSIS`、`FWLIB/inc`、`User` 三个 include 路径；
3. 烧 `self-test`，按 LED → 蜂鸣器 → 循迹 → MPU6050 → 电机（抬起轮子）顺序自检；
4. 串口 115200 看输出，确认 `SYSCLK=72000000`、`MPU6050 OK`、循迹 mask 随遮挡变化；
5. 再换 `versions/` 里的整机版本，按现场调参。

本仓库**不包含** `.uvprojx`、`.hex`、`.map` 等本机工程/编译产物；需要按上面的步骤自建工程。每个独立版本（v2/v3/single-file）直接替换工程里的 `main.c` 即可。

## 5. 实际测试与已知限制

**烧毁前**：完成电源/传感器/电机自检，整机可以正常循迹、转向和声光响应；具体调试过程见 [`docs/bringup.md`](docs/bringup.md)。

**没做完/没做好的**：

- 题目要求“两次运行 + 自主路径规划”没有实现；T 口没有单独的路口决策，靠 PID 自然跟随；
- 没有编码器，出口前进距离是开环时间估算，电池电压下降后会偏；
- 陀螺积分会漂移，只用于 READY 回正和丢线保持；
- 最终简化版牺牲了完整状态机的一些功能，换来“能跑”；
- 烧毁后没有修复，也没有参加正式测评。

这些限制是项目真实的一部分，不是仓库的“待办清单美化”。

## 6. 失败复盘

测评前关键器件烧毁，未参加正式测评。具体烧毁器件、发生时的操作、电源电压/电流没有完整记录，所以仓库不编造根因。复盘和如果重做的检查项见 [`docs/failure-analysis.md`](docs/failure-analysis.md)。

## 7. AI 协作 / 代码边界

- **AI 辅助**：固件框架、接线图/布局图绘制、文档初稿、调试建议。
- **我负责**：硬件方案与器件选型、接线和洞洞板焊接、电源/传感器/电机调试、测试记录、失败复盘、部分代码修改。
- 我能解释电源树、470µF/0.1µF/1N5819 的作用、DRV8833 EEP、MPU6050 I2C、循迹极性、各版本为什么退到静态 GPIO；代码能改、能调参，不把 AI 生成的框架说成独立手写。

## 8. 目录

```text
stm32f103-smart-car/
├─ README.md
├─ hardware/
│  ├─ wiring.md / wiring.png
│  ├─ perfboard.md / perfboard.png
│  └─ draw_wiring.py / draw_perfboard.py
├─ firmware/
│  ├─ self-test/              # 硬件自检
│  ├─ versions/               # v1 / single-file / v2 / v3
│  └─ tests/                  # 分项测试
└─ docs/
   ├─ bringup.md              # 上电/自检顺序
   ├─ failure-analysis.md     # 烧毁复盘
   ├─ code-map.md             # 每个 .c 的位置/入口/依赖核对
   └─ ai-collaboration.md     # AI 边界
```
