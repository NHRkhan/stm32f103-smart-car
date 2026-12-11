# -*- coding: utf-8 -*-
"""生成 STM32 智能小车 洞洞板焊接布局图 v3"""
from PIL import Image, ImageDraw, ImageFont

S = 2
P = 34
X0, Y0 = 130, 165
NC, NR = 31, 47
W, H = X0 + NC * P + 60, Y0 + NR * P + 105

F = "C:/Windows/Fonts/msyh.ttc"
FB = "C:/Windows/Fonts/msyhbd.ttc"
_c = {}


def font(sz, bold=False):
    k = (sz, bold)
    if k not in _c:
        _c[k] = ImageFont.truetype(FB if bold else F, int(sz * S))
    return _c[k]


img = Image.new("RGB", (W * S, H * S), (255, 255, 255))
d = ImageDraw.Draw(img)

C_TXT = (33, 37, 41)
C_GREY = (120, 127, 135)
C_RED = (200, 40, 30)
C_ORG = (225, 125, 0)
C_GRN = (20, 130, 60)
C_BLK = (55, 60, 65)
C_BLU = (25, 105, 210)
C_PUR = (130, 45, 175)
C_BORDER = (150, 157, 165)
C_YEL = (150, 110, 10)


def T(x, y, s, sz=10, col=C_TXT, bold=False, anchor="la"):
    d.text((x * S, y * S), s, font=font(sz, bold), fill=col, anchor=anchor)


def hx(c): return X0 + (c - 1) * P
def hy(r): return Y0 + (r - 1) * P


def L(pts, col, w=3):
    d.line([(p[0] * S, p[1] * S) for p in pts], fill=col, width=max(1, int(w * S)), joint="curve")


def DASH(pts, col, w=5, seg=11):
    for i in range(len(pts) - 1):
        x1, y1 = pts[i]
        x2, y2 = pts[i + 1]
        dx, dy = x2 - x1, y2 - y1
        dist = (dx * dx + dy * dy) ** 0.5
        n = max(1, int(dist / seg))
        for k in range(0, n, 2):
            t1 = k / n
            t2 = min(1.0, (k + 1) / n)
            L([(x1 + dx * t1, y1 + dy * t1), (x1 + dx * t2, y1 + dy * t2)], col, w)


def DOT(x, y, col, r=4.5):
    d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=col)


def BLK(c1, r1, c2, r2, fill, outline, w=2, rad=5):
    x1, y1 = hx(c1) - P * .44, hy(r1) - P * .44
    x2, y2 = hx(c2) + P * .44, hy(r2) + P * .44
    d.rounded_rectangle([x1 * S, y1 * S, x2 * S, y2 * S], radius=rad * S, fill=fill,
                        outline=outline, width=w * S)
    for c in range(c1, c2 + 1):
        for r in range(r1, r2 + 1):
            d.ellipse([(hx(c) - 3) * S, (hy(r) - 3) * S, (hx(c) + 3) * S, (hy(r) + 3) * S],
                      fill=(255, 255, 255), outline=(145, 150, 155), width=S)


def TAP(x1, y1, x2, y2, col, w=2.5):
    """带白边的引出线：白边会在跨越母线处留下缺口，表示“跨过不连接”"""
    d.line([(x1 * S, y1 * S), (x2 * S, y2 * S)], fill=(255, 255, 255), width=int((w + 5) * S))
    d.line([(x1 * S, y1 * S), (x2 * S, y2 * S)], fill=col, width=int(w * S))


# ================= 标题 =================
T(44, 28, "智能小车 · 洞洞板焊接布局图", 26, C_TXT, True)
T(44, 70, "8×12cm 洞洞板（31 列 × 47 行，孔距 2.54mm）· 俯视图 · 蓝字 = 该脚接到哪里", 11.5, C_GREY)

# ================= 板子 =================
bx1, by1 = hx(1) - 26, hy(1) - 26
bx2, by2 = hx(NC) + 26, hy(NR) + 26
d.rounded_rectangle([bx1 * S, by1 * S, bx2 * S, by2 * S], radius=10 * S, fill=(252, 252, 250),
                    outline=(110, 115, 120), width=3 * S)
for r in range(1, NR + 1):
    for c in range(1, NC + 1):
        x, y = hx(c), hy(r)
        d.ellipse([(x - 2) * S, (y - 2) * S, (x + 2) * S, (y + 2) * S], fill=(213, 216, 219))
for c in range(1, NC + 1):
    if c % 5 == 1 or c == NC:
        T(hx(c), by1 - 16, str(c), 8.5, C_GREY, False, "ms")
for r in range(1, NR + 1):
    if r % 5 == 1 or r == NR:
        T(bx1 - 12, hy(r), str(r), 8.5, C_GREY, False, "rm")
T(bx1 - 12, by1 - 16, "行列", 8, C_GREY, False, "rm")
for (c, r) in ((1, 1), (NC, 1), (1, NR), (NC, NR)):
    d.ellipse([(hx(c) - 10) * S, (hy(r) - 10) * S, (hx(c) + 10) * S, (hy(r) + 10) * S],
              outline=(110, 115, 120), width=2 * S, fill=(255, 255, 255))

# ================= ① 电源区 =================

BLK(2, 2, 3, 3, (255, 248, 220), (200, 150, 30))
T(hx(2), hy(2), "+", 11, C_RED, True, "mm")
T(hx(3), hy(2), "−", 11, C_BLK, True, "mm")
T(hx(4), hy(2) - 6, "电池 2P 端子（电池盒引线）", 9, C_YEL, True, "lm")

BLK(2, 5, 2, 6, (255, 240, 240), C_RED)
T(hx(4), hy(5.2), "D1 1N5819", 9, C_RED, True, "lm")
T(hx(4), hy(6.2), "防反接（色环朝下）", 8.5, C_GREY, False, "lm")

BLK(11, 1, 20, 6, (255, 245, 235), C_ORG)
T(hx(15.5), hy(2) - 10, "升降压模块（3-15V→5V）", 12.5, (170, 90, 10), True, "mm")
T(hx(15.5), hy(3) + 4, "IN+   IN−          OUT+   OUT−", 9.5, (170, 90, 10), False, "mm")
T(hx(15.5), hy(4) + 18, "上电前先空载测，输出=5.00V", 9.5, C_ORG, True, "mm")
for c, s, col in ((11, "IN+", C_RED), (12, "IN−", C_BLK), (19, "OUT+", C_ORG), (20, "OUT−", C_BLK)):
    T(hx(c), hy(5) + 20, s, 8.5, col, True, "mm")

BLK(23, 2, 24, 3, (240, 245, 255), (100, 130, 200))
T(hx(24.6), hy(2), "100µF/16V", 8.5, (60, 90, 160), True, "lm")
T(hx(24.6), hy(3), "（并在 5V↔GND）", 8, C_GREY, False, "lm")
BLK(23, 5, 24, 6, (240, 245, 255), (100, 130, 200))
T(hx(24.6), hy(5.5), "0.1µF", 8.5, (60, 90, 160), True, "lm")

# ================= ② 母线 =================
RAILS = [(8, 2, 29, C_RED, "6V"), (9, 13, 27, C_ORG, "5V"),
         (10, 2, 29, C_GRN, "3.3V"), (11, 4, 30, C_BLK, "GND")]
for r, c1, c2, col, name in RAILS:
    DASH([(hx(c1), hy(r)), (hx(c2), hy(r))], col, 5)
    cx = hx(26)
    d.rounded_rectangle([(cx - 27) * S, (hy(r) - 10) * S, (cx + 27) * S, (hy(r) + 10) * S],
                        radius=4 * S, fill=(255, 255, 255), outline=col, width=2 * S)
    T(cx, hy(r), name, 9.5, col, True, "mm")

# ================= ③ 主控 =================
BLK(10, 12, 18, 31, (232, 240, 254), (60, 90, 160), 3, 8)
T(hx(14), hy(21) + 2, "STM32F103C8T6", 11.5, (28, 50, 110), True, "mm")
T(hx(14), hy(22) + 10, "母座 2×20", 8.5, (60, 90, 160), False, "mm")

LEFT = ["VBAT", "PC13", "PC14", "PC15", "PA0", "PA1", "PA2", "PA3", "PA4", "PA5",
        "PA6", "PA7", "PB0", "PB1", "PB10", "PB11", "PB12", "PB13", "PB14", "PB15"]
RIGHT = ["3V3", "GND", "5V", "PA15", "PB3", "PB4", "PB5", "PB6", "PB7", "PB8",
         "PB9", "PA8", "PA9", "PA10", "PA11", "PA12", "PA13", "PA14", "5V", "GND"]
USED_L = {"PA0", "PA1", "PA2", "PA3", "PA4", "PA5", "PA6", "PA7", "PB0", "PB1", "PB12", "PB13"}
USED_R = {"3V3", "GND", "5V", "PB5", "PB6", "PB7"}
NOTE_L = {"PA0": "→IN1", "PA1": "→IN2", "PA2": "→IN3", "PA3": "→IN4",
          "PA4": "←循迹1", "PA5": "←2", "PA6": "←3", "PA7": "←4",
          "PB0": "←5", "PB1": "←6", "PB12": "→LED1", "PB13": "→LED2"}
NOTE_R = {"PB5": "→蜂鸣", "PB6": "→SCL", "PB7": "→SDA"}
for i, nm in enumerate(LEFT):
    r = 12 + i
    hot = nm in USED_L
    DOT(hx(10), hy(r), C_BLU if hot else (178, 182, 190), 4)
    if hot:
        T(hx(10) + 10, hy(r), nm, 8.5, C_BLU, True, "lm")
        T(hx(10) + 48, hy(r), NOTE_L.get(nm, ""), 7.5, C_GREY, False, "lm")
    else:
        T(hx(10) + 10, hy(r), nm, 8, (158, 162, 170), False, "lm")
for i, nm in enumerate(RIGHT):
    r = 12 + i
    hot = nm in USED_R
    DOT(hx(18), hy(r), C_BLU if hot else (178, 182, 190), 4)
    if hot:
        T(hx(18) - 10, hy(r), nm, 8.5, C_BLU, True, "rm")
        T(hx(18) - 48, hy(r), NOTE_R.get(nm, ""), 7.5, C_GREY, False, "rm")
    else:
        T(hx(18) - 10, hy(r), nm, 8, (158, 162, 170), False, "rm")
T(hx(14), hy(31) + 28, "↓ USB 口 / 复位键 朝这个方向", 8.5, C_GREY, False, "mm")

# ================= ④ 循迹 =================
for i in range(6):
    r = 15 + i * 2
    BLK(3, r, 5, r, (255, 250, 240), (200, 150, 30))
    T(hx(3), hy(r), "V", 8, C_GRN, True, "mm")
    T(hx(4), hy(r), "G", 8, C_BLK, True, "mm")
    T(hx(5), hy(r), "O", 8, C_BLU, True, "mm")
    T(hx(2) - 4, hy(r), f"S{i+1}", 9.5, C_YEL, True, "rm")
    T(hx(6), hy(r), (f"O→PA{4+i}" if i < 4 else f"O→PB{i-4}"), 8, C_BLU, True, "lm")
T(hx(1) + 4, hy(26) + 24, "V=VCC→3.3V", 8, C_GREY, False, "lm")
T(hx(1) + 4, hy(26) + 38, "G=GND", 8, C_GREY, False, "lm")
L([(hx(3), hy(15)), (hx(3), hy(25))], C_GRN, 4)
L([(hx(4), hy(15)), (hx(4), hy(25))], C_BLK, 4)
TAP(hx(3), hy(15), hx(3), hy(10), C_GRN, 2.5)
DOT(hx(3), hy(10), C_GRN)
TAP(hx(4), hy(15), hx(4), hy(11), C_BLK, 2.5)
DOT(hx(4), hy(11), C_BLK)

# ================= ⑤ 外设 =================
BLK(21, 13, 24, 14, (248, 240, 255), (110, 60, 160))
T(hx(22.5), hy(13) - 22, "MPU6050 座 2×4", 9.5, (110, 60, 160), True, "mm")
T(hx(25), hy(13), "VCC→3.3V   GND→GND", 8, C_GRN, True, "lm")
T(hx(25), hy(14), "SCL→PB6   SDA→PB7   ADO→GND", 8, C_PUR, True, "lm")
T(hx(25), hy(15), "＋0.1µF 并在 VCC↔GND", 8, (190, 30, 30), True, "lm")

BLK(21, 17, 23, 17, (255, 245, 235), (200, 120, 30))
T(hx(22), hy(17) - 26, "蜂鸣器 3P", 9.5, (170, 90, 10), True, "mm")
T(hx(24), hy(17), "VCC→3.3V  GND→GND  I/O→PB5", 8, C_BLU, True, "lm")

BLK(21, 20, 22, 20, (255, 240, 240), (200, 60, 60))
T(hx(21.5), hy(20), "LED1", 9, (200, 60, 60), True, "mm")
BLK(24, 20, 25, 20, (245, 245, 245), (120, 120, 140))
T(hx(24.5), hy(20), "330Ω", 8, C_GREY, True, "mm")
T(hx(26), hy(20), "阳极→PB12，阴极→330Ω→GND", 8, C_BLU, True, "lm")

BLK(21, 23, 22, 23, (255, 240, 240), (200, 60, 60))
T(hx(21.5), hy(23), "LED2", 9, (200, 60, 60), True, "mm")
BLK(24, 23, 25, 23, (245, 245, 245), (120, 120, 140))
T(hx(24.5), hy(23), "330Ω", 8, C_GREY, True, "mm")
T(hx(26), hy(23), "阳极→PB13，阴极→330Ω→GND", 8, C_BLU, True, "lm")

BLK(21, 27, 23, 27, (240, 248, 255), (60, 110, 180))
T(hx(22), hy(27) - 26, "SWD 4P", 9.5, (40, 80, 150), True, "mm")
T(hx(24), hy(27) - 6, "3V3 / SWDIO→PA13", 8, (40, 80, 150), True, "lm")
T(hx(24), hy(27) + 8, "SWCLK→PA14 / GND", 8, (40, 80, 150), True, "lm")

# ================= ⑥ 驱动 =================
BLK(10, 34, 16, 35, (255, 240, 230), (200, 80, 20), 3)
T(hx(13), hy(34) - 48, "DRV8833 母座 2×6", 11, (170, 60, 10), True, "mm")
T(hx(13), hy(34) - 30, "（引脚位置按模块丝印对号入座）", 8, C_GREY, False, "mm")
T(hx(10), hy(35) + 26, "IN1~4←PA0~PA3    EEP←3.3V    VCC←6V母线    GND←GND母线    ULT→悬空", 8, C_RED, True, "lm")

BLK(18, 34, 19, 35, (240, 245, 255), (100, 130, 200))
T(hx(20.5), hy(34) + 2, "470µF/16V", 8.5, (60, 90, 160), True, "lm")
T(hx(20.5), hy(35), "＋0.1µF 瓷片并联，正极接 VCC", 8, C_GREY, False, "lm")

BLK(21, 37, 22, 38, (255, 248, 220), (200, 150, 30))
T(hx(21.5), hy(37) - 20, "左电机 2P", 9, C_YEL, True, "mm")
T(hx(21.5), hy(38) + 18, "接 OUT1 / OUT2", 8, C_GREY, False, "ms")
BLK(25, 37, 26, 38, (255, 248, 220), (200, 150, 30))
T(hx(25.5), hy(37) - 20, "右电机 2P", 9, C_YEL, True, "mm")
T(hx(25.5), hy(38) + 18, "接 OUT3 / OUT4", 8, C_GREY, False, "ms")

# ================= 电源连线（只画短距离的）=================
TAP(hx(2), hy(3) + 14, hx(2), hy(4) - 14, C_RED)          # 电池+ → D1
TAP(hx(2), hy(6) + 14, hx(2), hy(8), C_RED)               # D1 → 6V 母线
DOT(hx(2), hy(8), C_RED)
L([(hx(3), hy(3) + 14), (hx(3), hy(4)), (hx(1), hy(4)), (hx(1), hy(11)), (hx(4), hy(11))], C_BLK, 2.5)
TAP(hx(11), hy(6) + 15, hx(11), hy(8), C_RED)             # IN+ → 6V
DOT(hx(11), hy(8), C_RED)
TAP(hx(12), hy(6) + 15, hx(12), hy(11), C_BLK)            # IN− → GND
DOT(hx(12), hy(11), C_BLK)
TAP(hx(19), hy(6) + 15, hx(19), hy(9), C_ORG)             # OUT+ → 5V
DOT(hx(19), hy(9), C_ORG)
TAP(hx(24), hy(3) + 14, hx(24), hy(9), C_ORG)             # 100µF → 5V
DOT(hx(24), hy(9), C_ORG)
TAP(hx(23), hy(6) + 14, hx(23), hy(9), C_BLK)             # 电容地
DOT(hx(23), hy(9), C_BLK)
# MCU 电源脚
TAP(hx(18), hy(12) - 7, hx(18), hy(10), C_GRN)
DOT(hx(18), hy(10), C_GRN)
TAP(hx(18), hy(13), hx(19), hy(13), C_BLK)
TAP(hx(19), hy(13), hx(19), hy(11), C_BLK)
DOT(hx(19), hy(11), C_BLK)
TAP(hx(18), hy(14), hx(20), hy(14), C_ORG)
TAP(hx(20), hy(14), hx(20), hy(9), C_ORG)
DOT(hx(20), hy(9), C_ORG)

# ================= 备注 =================
nx, ny = hx(1), hy(40)
d.rounded_rectangle([nx * S, ny * S, (nx + 690) * S, (ny + 216) * S], radius=8 * S,
                    outline=C_BORDER, width=2 * S, fill=(255, 253, 245))
T(nx + 14, ny + 10, "焊接策略：哪里可以直接焊锡、哪里必须拉导线", 11.5, C_TXT, True)
lines = [
    "① 元件固定：模块/端子/排针的引脚穿孔后正常焊接，每个焊盘只焊一根针。",
    "② 相邻 1~2 个孔的同一网络：烙铁直接把锡拖过去（只限紧挨着的孔）。",
    "③ 超过 2 个孔：一律拉导线走板子背面，不要在孔的间隙里拉长锡桥。",
    "④ 虚线粗线（四条母线）：改用 0.8mm 单芯绝缘导线沿板边走，到点剥皮搭焊。",
    "⑤ 信号线用细漆包线/网线芯走背面；电源线与信号线分开，不长距离平行。",
    "⑥ 每焊完一个模块，蜂鸣档量：电源对地不通、相邻两孔不通，再上电。",
]
for i, s in enumerate(lines):
    T(nx + 14, ny + 40 + i * 25, s, 9, C_TXT)

lx, ly = hx(1), by2 + 22
T(lx, ly, "图例：", 10, C_TXT, True)
LEG = [(C_RED, "6V"), (C_ORG, "5V"), (C_GRN, "3.3V"), (C_BLK, "GND"), (C_BLU, "信号"), (C_PUR, "I2C")]
xx = lx + 52
for c, s in LEG:
    L([(xx, ly + 5), (xx + 26, ly + 5)], c, 5)
    T(xx + 30, ly + 5, s, 9, C_TXT, False, "lm")
    xx += 92
T(lx, ly + 22, "实心圆点 = 电气连接；虚线粗线 = 用 0.8mm 单芯导线走的母线（不用裸铜排焊）", 8.5, C_GREY)
T(lx, ly + 38, "电容不用精确：470µF 可用 ≥100µF 代，0.1µF 可用 0.22~1µF 代，耐压 ≥16V", 8.5, (190, 30, 30), True)

img = img.resize((W, H), Image.LANCZOS)
img.save("perfboard.png")
print("saved", img.size)
