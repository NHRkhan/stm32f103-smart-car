# -*- coding: utf-8 -*-
"""生成 STM32F103C8T6 智能小车 接线图"""
from PIL import Image, ImageDraw, ImageFont

S = 2  # 超采样倍数
W, H = 1800, 2115

C_RED    = (200, 40, 30)     # 6V
C_ORANGE = (235, 140, 0)     # 5V
C_GREEN  = (20, 130, 60)     # 3.3V
C_BLACK  = (55, 60, 65)      # GND
C_BLUE   = (25, 105, 210)    # 信号
C_PURPLE = (130, 45, 175)    # I2C
C_TEXT   = (33, 37, 41)
C_GREY   = (110, 117, 125)
C_BORDER = (150, 157, 165)
C_FRAME  = (232, 236, 240)
C_WHITE  = (255, 255, 255)

FB = "C:/Windows/Fonts/msyhbd.ttc"
FR = "C:/Windows/Fonts/msyh.ttc"
_cache = {}


def font(size, bold=False):
    key = (size, bold)
    if key not in _cache:
        _cache[key] = ImageFont.truetype(FB if bold else FR, size * S)
    return _cache[key]


img = Image.new("RGB", (W * S, H * S), C_WHITE)
d = ImageDraw.Draw(img)


def T(x, y, s, size=15, color=C_TEXT, bold=False, anchor="la"):
    d.text((x * S, y * S), s, font=font(size, bold), fill=color, anchor=anchor)


def R(x, y, w, h, fill=C_WHITE, outline=C_BORDER, width=2, r=10):
    d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], radius=r * S,
                        fill=fill, outline=outline, width=width * S)


def L(pts, color, width=3, joint=True):
    d.line([(p[0] * S, p[1] * S) for p in pts], fill=color, width=int(width * S), joint="curve" if joint else None)


def DOT(x, y, color, r=5):
    d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=color)


def ARROW(x1, y1, x2, y2, color, width=3, head=9):
    L([(x1, y1), (x2, y2)], color, width)
    import math
    a = math.atan2(y2 - y1, x2 - x1)
    d.polygon([(x2 * S, y2 * S),
               ((x2 - head * math.cos(a - 0.42)) * S, (y2 - head * math.sin(a - 0.42)) * S),
               ((x2 - head * math.cos(a + 0.42)) * S, (y2 - head * math.sin(a + 0.42)) * S)], fill=color)


def TAG(x, y, s, color, size=13, anchor="ms"):
    """线上标签（带白底，压住线）"""
    f = font(size)
    bb = d.textbbox((x * S, y * S), s, font=f, anchor=anchor)
    d.rectangle([bb[0] - 3 * S, bb[1] - 1 * S, bb[2] + 3 * S, bb[3] + 1 * S], fill=C_WHITE)
    d.text((x * S, y * S), s, font=f, fill=color, anchor=anchor)


# ============================== 标题 ==============================
T(50, 30, "STM32F103C8T6 智能小车 · 硬件接线图", 34, C_TEXT, True)
T(50, 78, "6V 电池盒 + 降压模块 · DRV8833 双路电机驱动 · MPU6050 · 6 路循迹 · 蜂鸣器 · 2×LED · 开关",
  16, C_GREY)

# ============================== ① 电源部分 ==============================
R(40, 112, 1720, 420, C_FRAME, C_BORDER, 2, 12)
T(60, 124, "①  电源部分（先接电源，确认电压正确后再插模块）", 21, C_TEXT, True)

# 电池盒
R(80, 205, 200, 110, (255, 248, 220), (200, 150, 30), 3)
T(180, 232, "6V 电池盒", 17, C_TEXT, True, "mm")
T(180, 258, "4×AA（6V）", 14, C_GREY, False, "mm")
T(180, 282, "红线=正极 黑线=负极", 12, C_GREY, False, "mm")
ARROW(285, 260, 335, 260, C_RED, 4, 10)

# 电源开关
R(340, 228, 110, 64, C_WHITE, (200, 150, 30), 3)
T(395, 248, "电源开关", 15, C_TEXT, True, "mm")
T(395, 272, "（串在正极）", 12, C_GREY, False, "mm")
ARROW(455, 260, 505, 260, C_RED, 4, 10)
DOT(540, 260, C_RED)
T(540, 232, "6V 母线", 14, C_RED, True, "ms")

# 降压模块
R(600, 195, 250, 130, (255, 245, 235), (235, 140, 0), 3)
T(725, 216, "DC-DC 升降压模块", 16, C_TEXT, True, "mm")
T(725, 240, "输入 3-15V，4×AA 可用", 13, C_GREY, False, "mm")
T(725, 262, "IN 6V → OUT 5.0V", 13, C_ORANGE, False, "mm")
T(725, 286, "IN- / OUT- 与地共连", 12, C_GREY, False, "mm")
ARROW(540, 260, 598, 260, C_RED, 4, 10)

# 电源分配说明框
R(900, 175, 830, 290, C_WHITE, C_BORDER, 2)
T(920, 190, "电源分配（记住这 4 条线）", 17, C_TEXT, True)
yy = 222
for s, c in [
    ("6V（红）  电池+ → 开关 → ①DRV8833 的 VCC（电机电源）  ②升降压模块 IN+", C_RED),
    ("5V（橙）  升降压 OUT+ → STM32 的 5V 脚（板载 AMS1117 再稳出 3.3V）", C_ORANGE),
    ("3.3V（绿）STM32 的 3.3V 脚 → MPU6050 VCC、循迹×6 VCC、蜂鸣器 VCC、DRV8833 的 EEP", C_GREEN),
    ("GND（黑） 电池−、降压 IN−/OUT−、STM32 GND、DRV8833 GND、所有模块 GND 必须全部连通", C_BLACK),
]:
    T(920, yy, s, 14.5, c)
    yy += 32
T(920, 360, "★ DC-DC 输出必须先用万用表量到 5.0V 左右，再接到 STM32 的 5V 脚！", 15, (190, 30, 30), True)
T(920, 390, "★ 电机电源（6V）与单片机电源（5V）分开走，只在 GND 处汇合（共地）。", 14.5, C_GREY)
T(920, 418, "★ 升降压模块选择见《接线说明》文档；LM2596 在 6V 输入下不稳定，不推荐。", 14.5, C_GREY)

# 6V 到 DRV8833 的红线（走下方）—— 在文件末尾统一绘制，避免被 ② 框体遮住
T(700, 496, "6V → DRV8833 VCC（电机电源）", 14, C_RED, True, "ms")

# ============================== ② 信号接线 ==============================
R(40, 548, 1720, 950, C_FRAME, C_BORDER, 2, 12)
T(60, 560, "②  信号接线", 21, C_TEXT, True)

# ---- STM32 主控 ----
sx, sy, sw, sh = 620, 640, 380, 705
R(sx, sy, sw, sh, (232, 240, 254), (60, 90, 160), 3)
T(sx + sw / 2, sy + 26, "STM32F103C8T6", 20, (28, 50, 110), True, "mm")
T(sx + sw / 2, sy + 52, "最小系统板（Blue Pill）", 14, (60, 90, 160), False, "mm")
L([(sx + 20, sy + 70), (sx + sw - 20, sy + 70)], (150, 175, 215), 2)

LEFT_PINS = [
    ("PA4", 700, "1"),
    ("PA5", 745, "2"),
    ("PA6", 790, "3"),
    ("PA7", 835, "4"),
    ("PB0", 880, "5"),
    ("PB1", 925, "6"),
    ("PB5", 1030, ""),
    ("PB12", 1120, ""),
    ("PB13", 1180, ""),
]
RIGHT_PINS = [
    ("PA0", 700), ("PA1", 745), ("PA2", 790), ("PA3", 835),
    ("PB6", 940), ("PB7", 985),
]
for name, y, _ in LEFT_PINS:
    T(sx + 8, y, name, 15, (28, 50, 110), True, "lm")
for name, y in RIGHT_PINS:
    T(sx + sw - 8, y, name, 15, (28, 50, 110), True, "rm")

T(sx + sw / 2, 1268, "3.3V（输出）→ 各模块 3.3V    GND → 公共地", 12.5, C_GREEN, False, "mm")
T(sx + sw / 2, 1293, "下载：PA13=SWDIO  PA14=SWCLK（ST-Link）", 12.5, C_GREY, False, "mm")
T(sx + sw / 2, 1318, "串口：PA9=TX  PA10=RX（可选）    BOOT0 跳线帽 = 0", 12.5, C_GREY, False, "mm")
T(sx + 8, 1215, "PB11 预留（可接按键，另一端接 GND）", 12, C_GREY, False, "lm")

# ---- 左：6 路循迹 ----
bx, by, bw = 80, 640, 470
R(bx, by, bw, 300, C_WHITE, (200, 120, 30), 3)
T(bx + 16, by + 12, "6 路红外反射式循迹传感器（74HC14D 整形输出）", 15.5, (170, 90, 10), True)
T(bx + 16, by + 36, "从左到右 = 1~6 号；OUT 数字输出；VCC → 3.3V，GND → GND", 12.5, C_GREEN)
for i, (name, y, s) in enumerate(LEFT_PINS[:6]):
    L([(bx + bw, y), (sx, y)], C_BLUE, 3)
    T(bx + 16, y, f"{s} 号  OUT", 14, C_TEXT, False, "lm")
    T(bx + bw - 10, y, f"→ {name}", 13, C_BLUE, True, "rm")

# ---- 左：蜂鸣器 ----
R(bx, 960, bw, 90, C_WHITE, (200, 120, 30), 3)
T(bx + 16, 974, "低电平触发蜂鸣器模块", 16, (170, 90, 10), True)
T(bx + 16, 998, "VCC→3.3V  GND→GND", 12.5, C_GREEN)
T(bx + 16, 1020, "I/O → PB5（引脚拉低 = 鸣叫）", 12.5, C_GREY)
L([(bx + bw, 1030), (sx, 1030)], C_BLUE, 3)

# ---- 左：LED ----
R(bx, 1070, bw, 130, C_WHITE, (200, 120, 30), 3)
T(bx + 16, 1084, "LED 指示灯 ×2（各串 330Ω 限流电阻）", 16, (170, 90, 10), True)
T(bx + 16, 1106, "LED1：阳极→PB12，阴极→330Ω→GND", 12.5, C_GREY)
T(bx + 16, 1166, "LED2：阳极→PB13，阴极→330Ω→GND", 12.5, C_GREY)
L([(bx + bw, 1120), (sx, 1120)], C_BLUE, 3)
L([(bx + bw, 1180), (sx, 1180)], C_BLUE, 3)

# ---- 左：电机与驱动注意事项 ----
R(bx, 1220, bw, 125, (255, 250, 235), (200, 150, 30), 3)
T(bx + 16, 1232, "TT 黄色减速马达 · 电流提示", 15, (170, 110, 10), True)
T(bx + 16, 1258, "3~6V，6V 空载约 0.2A/个，正常跑约 0.4A/个", 12, C_TEXT)
T(bx + 16, 1281, "堵转电流可达 1.5A，超过 DRV8833 的 1A/路", 12, C_TEXT)
T(bx + 16, 1304, "→ 别长时间堵转，PWM 建议不超过 80%", 12, C_GREY)
T(bx + 16, 1327, "→ 芯片发烫：电池换 4.8V 或串 1 只二极管", 12, C_GREY)

# ---- 右：DRV8833 ----
dx, dy, dw, dh = 1240, 640, 480, 350
R(dx, dy, dw, dh, (255, 245, 235), (200, 80, 20), 3)
T(dx + 16, dy + 12, "DRV8833 双路电机驱动模块", 17, (170, 60, 10), True)
T(dx + 16, dy + 36, "1A / 路，2.7~10.8V 电机电源", 12.5, C_GREY)
for i, (name, y) in enumerate(RIGHT_PINS[:4]):
    L([(sx + sw, y), (dx, y)], C_BLUE, 3)
    T(dx + 16, y, ["IN1（A 通道）", "IN2（A 通道）", "IN3（B 通道）", "IN4（B 通道）"][i], 14, C_TEXT, False, "lm")
T(dx + 16, dy + 238, "EEP → 3.3V（nSLEEP 使能脚，必须接高电平，否则电机不转）", 12.5, C_GREEN)
T(dx + 16, dy + 264, "VCC → 6V 电机电源（电池经开关）      GND → 公共地", 12.5, C_RED)
T(dx + 16, dy + 290, "ULT → 悬空（nFAULT 故障输出，可选接 PB9）", 12.5, C_GREY)
T(dx + 16, dy + 316, "OUT1 / OUT2 → 左电机 M1     OUT3 / OUT4 → 右电机 M2", 12.5, C_GREY)

# 6V 红线进入 DRV8833 顶部

# ---- 右：电机 ----
R(1240, 1010, 230, 100, (240, 240, 245), (120, 120, 140), 3)
T(1355, 1036, "左电机 M1", 16, C_TEXT, True, "mm")
T(1355, 1064, "接 OUT1 / OUT2", 13, C_GREY, False, "mm")
T(1355, 1088, "转向反了就对调这两根", 11.5, C_GREY, False, "mm")
R(1490, 1010, 230, 100, (240, 240, 245), (120, 120, 140), 3)
T(1605, 1036, "右电机 M2", 16, C_TEXT, True, "mm")
T(1605, 1064, "接 OUT3 / OUT4", 13, C_GREY, False, "mm")
T(1605, 1088, "转向反了就对调这两根", 11.5, C_GREY, False, "mm")
for x in (1280, 1330):
    L([(x, 990), (x, 1010)], (120, 120, 140), 3)
for x in (1530, 1580):
    L([(x, 990), (x, 1010)], (120, 120, 140), 3)

# ---- 右：MPU6050 ----
R(1240, 1160, 480, 190, C_WHITE, (110, 60, 160), 3)
T(1256, 1174, "MPU6050 六轴姿态模块", 17, (110, 60, 160), True)
T(1256, 1198, "VCC→3.3V   GND→GND   ADO→GND（I2C 地址 0x68）", 12.5, C_GREEN)
T(1256, 1222, "XDA / XCL → 悬空（不接）    INT → 可选接 PA8", 12.5, C_GREY)
L([(sx + sw, 940), (1140, 940), (1140, 1250), (dx, 1250)], C_PURPLE, 3)
L([(sx + sw, 985), (1170, 985), (1170, 1300), (dx, 1300)], C_PURPLE, 3)
T(dx - 10, 1250, "SCL", 13, C_PURPLE, True, "rm")
T(dx - 10, 1300, "SDA", 13, C_PURPLE, True, "rm")
T(1256, 1272, "注：SCL / SDA 只走信号，永远不接任何电源！", 11.5, (180, 40, 40), True)
T(1256, 1294, "读不到数据时只把 VCC 改 5V，SCL/SDA 不动（PB6/PB7 5V 兼容）", 11, C_GREY)

# ---- 图例 ----
R(80, 1350, 470, 130, C_WHITE, C_BORDER, 2)
T(96, 1362, "线色说明", 15, C_TEXT, True)
leg = [("6V 电源", C_RED), ("5V 电源", C_ORANGE), ("3.3V 电源", C_GREEN),
       ("GND 地线", C_BLACK), ("信号线", C_BLUE), ("I2C 总线", C_PURPLE)]
for i, (s, c) in enumerate(leg):
    cx = 96 + (i % 2) * 225
    cy = 1396 + (i // 2) * 30
    L([(cx, cy), (cx + 34, cy)], c, 5)
    T(cx + 44, cy, s, 13, C_TEXT, False, "lm")

# ============================== 注意事项 ==============================
R(580, 1350, 1180, 130, (255, 252, 240), (200, 150, 30), 2)
T(596, 1362, "接线顺序与注意事项", 15, (150, 110, 10), True)
notes = [
    "1. 先量好 DC-DC 输出 = 5.0V 再插 STM32；正负极千万不要接反。",
    "2. 所有 GND（电池、降压、STM32、DRV8833、各模块）必须连在一起（共地）。",
    "3. DRV8833 的 EEP 必须接 3.3V 使能；电机不转先查这里。ULT 可悬空。",
]
for i, s in enumerate(notes):
    T(596, 1390 + i * 28, s, 13.5, C_TEXT)

# ============================== ③ 面包板额外元件 ==============================
def cap_v(x, ytop, ybot, color, gap=6, lw=3, pw=30):
    ym = (ytop + ybot) / 2
    L([(x, ytop), (x, ym - gap)], color, lw)
    L([(x, ym + gap), (x, ybot)], color, lw)
    L([(x - pw / 2, ym - gap), (x + pw / 2, ym - gap)], color, lw + 1)
    L([(x - pw / 2, ym + gap), (x + pw / 2, ym + gap)], color, lw + 1)
    return ym


def cap_left(x, y, color, gap=6, lw=3, ph=30):
    L([(x - 30, y), (x - gap, y)], color, lw)
    L([(x + gap, y), (x + 30, y)], color, lw)
    L([(x - gap, y - ph / 2), (x - gap, y + ph / 2)], color, lw + 1)
    L([(x + gap, y - ph / 2), (x + gap, y + ph / 2)], color, lw + 1)


def res_v(x, ytop, ybot, color, lw=3, w=20, rh=46):
    ym = (ytop + ybot) / 2
    L([(x, ytop), (x, ym - rh / 2)], color, lw)
    L([(x, ym + rh / 2), (x, ybot)], color, lw)
    R(x - w / 2, ym - rh / 2, w, rh, C_WHITE, color, 2, 3)


def diode_h(x, y, color, s=15):
    d.polygon([((x - s) * S, (y - s * 0.85) * S), ((x - s) * S, (y + s * 0.85) * S), ((x + s) * S, y * S)], fill=color)
    L([(x + s, y - s * 0.95), (x + s, y + s * 0.95)], color, 4)


R(40, 1512, 1720, 380, C_FRAME, C_BORDER, 2, 12)
T(60, 1524, "③  面包板测试：必须补上的电阻 / 电容 / 保护元件（共 6 处）", 20, C_TEXT, True)
T(1150, 1530, "面包板接触电阻大、线又长，这几颗东西省不得", 13, C_GREY)

CX = [60, 630, 1200]
CY = [1556, 1702]

# --- A 电池入口防反接 ---
x0, y0 = CX[0], CY[0]
T(x0, y0, "① 电池入口 · 防反接二极管", 14, C_TEXT, True)
L([(x0 + 10, y0 + 74), (x0 + 190, y0 + 74)], C_RED, 3)
diode_h(x0 + 230, y0 + 74, C_RED)
L([(x0 + 270, y0 + 74), (x0 + 430, y0 + 74)], C_RED, 3)
ARROW(x0 + 400, y0 + 74, x0 + 445, y0 + 74, C_RED, 3, 9)
T(x0 + 10, y0 + 44, "电池 +", 11.5, C_RED, True)
T(x0 + 230, y0 + 44, "1N5819", 12, C_TEXT, True, "ms")
T(x0 + 445, y0 + 92, "→ 开关", 11.5, C_RED, True, "rm")
T(x0, y0 + 112, "接反时二极管截止，救下降压模块和单片机；代价是降 0.3V", 11.5, C_GREY)

# --- B 5V 输出滤波 ---
x0, y0 = CX[1], CY[0]
T(x0, y0, "② 5V 输出 · 100µF + 0.1µF", 14, C_TEXT, True)
L([(x0 + 20, y0 + 52), (x0 + 460, y0 + 52)], C_ORANGE, 4)
L([(x0 + 20, y0 + 96), (x0 + 460, y0 + 96)], C_BLACK, 4)
T(x0 + 22, y0 + 30, "5V", 12, C_ORANGE, True)
T(x0 + 22, y0 + 76, "GND", 12, C_BLACK, True)
cap_v(x0 + 150, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 150 + 40, y0 + 74, "100µF", 11.5, C_TEXT, False, "lm")
cap_v(x0 + 330, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 330 + 40, y0 + 74, "0.1µF", 11.5, C_TEXT, False, "lm")
T(x0, y0 + 112, "并在 5V 与 GND 之间，尽量靠近 DC-DC 输出；长脚接 5V", 11.5, C_GREY)

# --- C 3.3V 去耦 ---
x0, y0 = CX[2], CY[0]
T(x0, y0, "③ 3.3V 去耦 · 0.1µF ×2", 14, C_TEXT, True)
L([(x0 + 20, y0 + 52), (x0 + 460, y0 + 52)], C_GREEN, 4)
L([(x0 + 20, y0 + 96), (x0 + 460, y0 + 96)], C_BLACK, 4)
T(x0 + 22, y0 + 30, "3.3V", 12, C_GREEN, True)
T(x0 + 22, y0 + 76, "GND", 12, C_BLACK, True)
cap_v(x0 + 150, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 150 + 40, y0 + 74, "0.1µF", 11.5, C_TEXT, False, "lm")
cap_v(x0 + 330, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 330 + 40, y0 + 74, "0.1µF", 11.5, C_TEXT, False, "lm")
T(x0, y0 + 112, "一颗贴 STM32 的 3.3V–GND，一颗贴 MPU6050 的 VCC–GND", 11.5, C_GREY)

# --- D DRV8833 电源储能 ---
x0, y0 = CX[0], CY[1]
T(x0, y0, "④ DRV8833 电源 · 470µF + 0.1µF", 14, C_TEXT, True)
L([(x0 + 20, y0 + 52), (x0 + 460, y0 + 52)], C_RED, 4)
L([(x0 + 20, y0 + 96), (x0 + 460, y0 + 96)], C_BLACK, 4)
T(x0 + 22, y0 + 30, "VCC 6V", 12, C_RED, True)
T(x0 + 22, y0 + 76, "GND", 12, C_BLACK, True)
ym = cap_v(x0 + 150, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 150 - 18, y0 + 46, "+", 15, C_RED, True, "mm")
T(x0 + 150 + 40, y0 + 74, "470µF", 11.5, C_TEXT, False, "lm")
cap_v(x0 + 340, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 340 + 40, y0 + 74, "0.1µF", 11.5, C_TEXT, False, "lm")
T(x0, y0 + 112, "正极（长脚）接 VCC。这颗最关键：电机启动瞬间靠它顶住", 11.5, C_GREY)

# --- E 电机两端消噪 ---
x0, y0 = CX[1], CY[1]
T(x0, y0, "⑤ 每个电机两端 · 0.1µF ×2", 14, C_TEXT, True)
L([(x0 + 30, y0 + 52), (x0 + 400, y0 + 52)], (120, 120, 140), 3)
L([(x0 + 30, y0 + 96), (x0 + 400, y0 + 96)], (120, 120, 140), 3)
T(x0 + 30, y0 + 36, "OUT1", 11.5, (120, 120, 140), True)
T(x0 + 30, y0 + 104, "OUT2", 11.5, (120, 120, 140), True)
cap_v(x0 + 170, y0 + 52, y0 + 96, C_BLACK)
T(x0 + 170 + 40, y0 + 74, "0.1µF", 11.5, C_TEXT, False, "lm")
d.ellipse([(x0 + 400 - 22) * S, (y0 + 74 - 22) * S, (x0 + 400 + 22) * S, (y0 + 74 + 22) * S],
          outline=(120, 120, 140), width=3 * S, fill=(240, 240, 245))
T(x0 + 400, y0 + 74, "M", 15, (120, 120, 140), True, "mm")
T(x0, y0 + 127, "直接并在电机两根引线上（越靠近电机越好），抑制电刷打火", 11.5, C_GREY)

# --- F EEP 上拉 ---
x0, y0 = CX[2], CY[1]
T(x0, y0, "⑥ EEP 上拉 · 10kΩ（可选）", 14, C_TEXT, True)
L([(x0 + 60, y0 + 44), (x0 + 300, y0 + 44)], C_GREEN, 4)
T(x0 + 56, y0 + 22, "3.3V", 12, C_GREEN, True)
L([(x0 + 30, y0 + 92), (x0 + 380, y0 + 92)], C_BLUE, 3)
T(x0 + 30, y0 + 100, "DRV8833 的 EEP（nSLEEP）", 11.5, C_BLUE, True)
res_v(x0 + 160, y0 + 44, y0 + 92, C_TEXT)
T(x0 + 176, y0 + 68, "10kΩ", 12, C_TEXT, True, "lm")
T(x0, y0 + 124, "加上拉更保险，也方便以后用 GPIO 控制使能；不想加就直接接 3.3V", 11.5, C_GREY)

T(60, 1858, "面包板三条铁律：① 电源轨左右两半要用短线跨接  ② 电机电流别走细线，直接从电池/开关引到 DRV8833  ③ 每次上电前先用万用表量 5V 和 3.3V",
  13, (190, 30, 30), True)

# ============================== 底部提示 ==============================
T(50, 1912, "接线小抄", 19, C_TEXT, True)
tips = [
    "① 电池正极 → 开关 → 6V 母线；6V 母线分两路：一路给升降压模块 IN+，一路给 DRV8833 的 VCC。",
    "② 升降压模块 OUT+（5.0V）→ STM32 的 5V 脚；OUT− 与电池负极相连。",
    "③ STM32 的 3.3V 脚 → MPU6050 VCC、6 路循迹 VCC、蜂鸣器 VCC、DRV8833 EEP（全部并联到 3.3V）。",
    "④ 循迹 6 路 OUT → PA4 / PA5 / PA6 / PA7 / PB0 / PB1；蜂鸣器 I/O → PB5；LED1→PB12、LED2→PB13（各串 330Ω）。",
    "⑤ 电机控制：PA0→IN1、PA1→IN2、PA2→IN3、PA3→IN4；OUT1/OUT2 接左电机，OUT3/OUT4 接右电机。",
    "⑥ MPU6050：SCL→PB6、SDA→PB7，ADO 接 GND；模块自带 I2C 上拉电阻，不用外加。",
]
for i, s in enumerate(tips):
    T(50, 1948 + i * 27, s, 14, C_TEXT)

# ==================== 跨区电源线（最后画，避免被框体填充遮住） ====================
# 6V：电池母线 → DRV8833 的 VCC
L([(540, 260), (540, 512), (1600, 512), (1600, 640)], C_RED, 4)
T(700, 496, "6V → DRV8833 VCC（电机电源）", 14, C_RED, True, "ms")
DOT(1600, 640, C_RED)
T(1612, 628, "6V", 13, C_RED, True, "ls")
# 5V：降压模块 OUT+ → STM32 的 5V 脚
L([(850, 260), (880, 260), (880, 504)], C_ORANGE, 4)
d.rectangle([(880 - 8) * S, (512 - 9) * S, (880 + 8) * S, (512 + 9) * S], fill=C_FRAME)
L([(880, 504), (880, 521)], C_ORANGE, 4)
L([(880, 521), (880, 640)], C_ORANGE, 4)
T(892, 502, "5V → STM32 5V 脚", 13.5, C_ORANGE, True, "ls")

img = img.resize((W, H), Image.LANCZOS)
img.save("wiring.png")
print("saved", img.size)