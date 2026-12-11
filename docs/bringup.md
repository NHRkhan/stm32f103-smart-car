# 上电与自检顺序

这份顺序是从 `firmware/self-test/README.md` 和当时的调试记录整理的，不是现场逐条日志。原则：**先电源，再传感器，最后电机；每次只增加一个变量。**

## 1. 上电前

- 电池电压：4×AA 满电约 6.4–6.5V，带负载约 5.8–6.0V；
- 用万用表量 5V、3.3V 对 GND 是否短路；
- 第一次调试用可调电源限流，不要直接上电池；
- 电机轮子悬空，避免一上电就冲出去；
- 确认 DRV8833 的 EEP 接 3.3V（nSLEEP），否则电机不转。

## 2. 只接 MCU + 传感器

烧 `firmware/self-test`，串口 115200，应该看到：

```text
SYSCLK = 72000000 Hz
[1] LED .............. blink x3 done
[2] Buzzer ........... beep x2 done
[3] Track sensors ...
[4] MPU6050 .......... OK   WHO_AM_I = 0x68
[5] Motor test ...
```

对应检查：

| 现象 | 先查 |
|---|---|
| 没有 `SYSCLK` | TX/RX 接反、波特率、没勾 MicroLIB |
| `SYSCLK` 不是 72MHz | 8MHz 晶振、`system_stm32f10x.c` |
| 蜂鸣器一直响 | 引脚电平反了、I/O 配置 |
| 循迹 mask 不变 | 传感器供电、电位器、引脚 |
| `MPU6050 FAIL` | VCC=3.3V、GND、SCL=PB6、SDA=PB7、ADO=GND |

## 3. 循迹极性

把车放在黑线上，看串口 mask：

- 压黑线时对应 bit 应为 1；
- 如果反了，改 `TRACK_INVERT`；
- 6 路顺序从左到右是 S1..S6，先用手/纸片逐路遮挡确认顺序。

## 4. 电机（轮子悬空）

- 先 `test_static` / `test_pwm` 确认电机能转、方向对；
- 再用 `test_duty_sweep` 找起转占空比；
- 右电机如果明显比左电机弱，记下补偿值；
- 电机启动瞬间电流大，电池/降压模块会被拉垮，出现复位先查 470µF 和电源余量。

## 5. 整机

- 先烧 `versions/v2-software-pwm` 或 `versions/v3-bangbang`，确认能直线/转向；
- 再试完整状态机 `versions/v1-state-machine`；
- 每次只改一个参数，记录“改了什么、现象、电压/电流”。

## 6. 烧毁后

关键器件烧毁后没有继续修复，也没有参加正式测评。复盘见 `docs/failure-analysis.md`。
