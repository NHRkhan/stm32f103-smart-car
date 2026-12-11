# 代码位置核对

核对日期：2026-12-12  
方法：直接读取每个 `.c` 的文件头注释、`#include` 依赖、`int main()` 数量和关键函数名（`Car_Init` / `BSP_Init` / `MPU6050_Init` 等），再对照它被放在哪个目录。

> 这是**静态核对**，不是重新编译。当前机器没有 Keil/ARM 工具链，仓库也不包含 `.uvprojx`；代码是否能编译以你当时的 Keil 工程为准。烧毁前小车能正常运行，这一点按你的实际调试结果记录。

## 结论

30 个 `.c` 文件的分类与功能基本对应：`tests/` 里没有整机状态机代码，`versions/` 里没有 `test_*.c` 测例，`self-test/` 的组件文件都没有自己的 `main()`。没有发现“把测试程序放进主程序”或“把主程序当测试”的情况。

## 分组核对

| 目录 | `.c` 数量 | `main()` 情况 | 依赖 | 判断 |
|---|---:|---|---|---|
| `firmware/self-test/` | 7 | `main.c` 有 1 个；`bsp.c` / `motor.c` / `mpu6050.c` / `track.c` / `usart.c` 都没有；`examples/demo_led_flow.c` 有 1 个（示例） | 组件都 `#include "bsp.h"`；示例只依赖 `stm32f10x.h` | 自检主程序 + 组件 + 单独示例，正确 |
| `firmware/versions/v1-state-machine/` | 4 | 只有 `main.c` 有 `main()`；`bsp.c` / `car.c` / `mpu6050.c` 没有 | 都 `#include "bsp.h"` | 完整模块化整机版本，正确 |
| `firmware/versions/single-file/` | 1 | `main_single.c` 有 1 个 | 只依赖 STM32 头文件；文件内自带 BSP/Car 逻辑 | 单文件整机版本，正确 |
| `firmware/versions/v2-software-pwm/` | 1 | `main_soft.c` 有 1 个 | 只依赖 `stm32f10x.h` | 独立整机版本，正确 |
| `firmware/versions/v3-bangbang/` | 1 | `main_bangbang.c` 有 1 个 | 只依赖 `stm32f10x.h` | 独立简化整机版本，正确 |
| `firmware/tests/` | 16 | 每个 `test_*.c` 都有且只有 1 个 `main()` | 只依赖 `stm32f10x.h` / `stm32f10x_gpio.h` / `stm32f10x_tim.h` 等；**没有** `Car_Init` / `BSP_Init` / `MPU6050_Init` | 分项测试，正确 |

## 几个容易放错的点

### 1. `v1-state-machine` 不能只拿一个文件编译

`main.c` 只是入口，调用 `Car_Init()` / `Car_Loop()`；真正逻辑在 `car.c`，底层在 `bsp.c`，IMU 在 `mpu6050.c`。四个文件要一起加进工程。不要把它和 `single-file/main_single.c` 同时加，否则 `Car_Init` 等符号会重复定义。

### 2. `single-file`、`v2`、`v3` 是独立程序

这三个版本各自有完整的 `main()`，直接替换工程里的 `main.c` 即可。它们不依赖 `bsp.c` / `car.c`。不要和 `v1` 的模块混编。

### 3. `tests/` 每个文件都是一个独立工程

16 个测试程序每个都有自己的 `main()`，一次只能烧一个。它们只验证某一件事（GPIO、PWM、占空比、传感器、方向），没有整机状态机。`test_line_static.c` 虽然能“看到黑线就走”，但它没有完整转向/状态机，所以仍归在测试，不归在 `versions/`。

### 4. `demo_led_flow.c` 是示例，不是自检主程序

它放在 `self-test/examples/`，只验证时钟/GPIO/下载链路。`self-test/main.c` 才是硬件自检入口；两个都有 `main()`，不要一起编译。

### 5. `v3-bangbang` 是“能跑”的简化版，不是功能最全的版本

它只有静态 GPIO 和最简循迹，没有角度环、编码识别、完整声光响应。把它放在 `versions/` 是因为它是整机代码，不是测试代码；不要因为它简单就当成测试程序。

## 仍需你确认的一点

`v3-bangbang` 被标成“烧毁前最后使用的简化版”，依据是文件修改时间（10/31 16:04，晚于 v2 的 16:01）和代码注释里“静态 GPIO 组合被反复验证”的记录。如果你记得最后烧录的是 `v2-software-pwm` 或其他版本，改 README 里的这一行即可；这不影响代码本身的归类。

## 复核建议

如果你要在 Keil 里再确认一次：

1. 新建 STM32F103C8 工程，按 `self-test/README.md` 配好标准库；
2. 先编译 `self-test`，确认 0 error；
3. 再分别编译 `versions/v1`（4 个 .c）和 `versions/v2` / `v3` / `single-file`（各 1 个 .c）；
4. 不要把所有目录一次性加进同一个工程。

编译通过/失败的结果可以补到这份文档里；当前仓库只做了静态核对。
