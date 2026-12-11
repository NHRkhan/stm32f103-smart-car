# 固件目录说明

```text
firmware/
├─ self-test/              # 硬件自检：先跑通这个
├─ versions/               # 整机/备选版本，按调试过程保留
│  ├─ v1-state-machine/    # 完整模块化 G 题状态机
│  ├─ single-file/         # 单文件完整逻辑
│  ├─ v2-software-pwm/     # 软件 PWM 版本
│  └─ v3-bangbang/         # 最终简化版（静态 GPIO）
└─ tests/                  # 分项测试，不是主程序
```

## 规则

1. **不要把所有 `.c` 一起加进工程。** `tests/` 里每个文件都有自己的 `main()`，和整机代码混编会重复定义。
2. **一次只烧一个主程序。** 整机版本在 `versions/`，自检在 `self-test/`，测试在 `tests/`。
3. **先自检，再整机。** 自检顺序见 `self-test/README.md` 和 `docs/bringup.md`。
4. **版本不要覆盖。** 想改参数就复制一份，保留原版本；这个仓库的价值之一就是能看到从完整状态机退到静态 GPIO 的过程。
5. **逐文件核对看 [`../docs/code-map.md`](../docs/code-map.md)。** 里面写了每个 `.c` 有没有 `main()`、依赖哪些头文件、为什么放在这个目录。

## 构建

Keil 5 + STM32F10x 标准外设库 3.5.0，芯片选 STM32F103C8，`STM32F10X_MD, USE_STDPERIPH_DRIVER`，勾 `Use MicroLIB`。详细步骤见 `self-test/README.md`。

仓库不包含 `.uvprojx`、`.hex`、`.map` 等本机工程/编译产物。
