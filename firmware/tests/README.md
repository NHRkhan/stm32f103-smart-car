# 分项测试程序（不是主程序）

这些 `test_*.c` 是排查硬件/驱动时单独烧录的测试程序，**不要**和 `versions/` 里的整机代码混在一起编译。每个文件通常只验证一件事，用法是整体替换工程里的 `main.c`，烧进去看现象。

| 文件 | 验证什么 |
|---|---|
| `test_hw.c` | 硬件逐个验证（不依赖 TIM4 时基） |
| `test_hw2.c` | 蜂鸣器极性 + 电机供电诊断 |
| `test_static.c` | 静态输出：两个电机通道固定正转，用万用表量 |
| `test_pwm.c` | TIM2 四路 PWM，50% 占空比正转 |
| `test_pwm2.c` | 软件 PWM 与硬件 TIM2 PWM 对比 |
| `test_pwm_sw.c` | 软件 PWM 版电机测试（不用 TIM2） |
| `test_pwm_bridge.c` | 判定 PWM 通路是否正常 |
| `test_duty.c` | 占空比阶梯，找电机最低起转占空比 |
| `test_duty_sweep.c` | 占空比扫描，重点找右电机起转点 |
| `test_sensor.c` | 5 路循迹传感器验证（靠蜂鸣器报编号） |
| `test_track_beep.c` | 用蜂鸣器读出当前有几路压黑线 |
| `test_line_static.c` | 最小逻辑：看到黑线就全速正转，看不到就停 |
| `test_line_dir.c` | 方向对照，找能让电机转的驱动方向 |
| `test_dir_ab.c` | 方向 A/B 轮流测试 |
| `test_dir2.c` | 方向 A/B 轮流测试（另一版写法） |
| `test_bisect.c` | 二分排查：电机一直转，传感器只控制蜂鸣器 |

## 使用顺序建议

1. 先 `test_hw` / `test_hw2` 确认供电、蜂鸣器、引脚；
2. `test_static` / `test_pwm*` 确认电机和驱动方向；
3. `test_duty*` 找起转占空比；
4. `test_sensor*` / `test_track_beep` 确认循迹顺序和极性；
5. 最后再烧 `versions/` 的整机代码。

这些测试程序是当时的排查工具，不是比赛最终代码；保留它们是为了让失败过程可复查。
