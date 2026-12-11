/**
  ******************************************************************************
  * @file    car.c
  * @brief   G题 寻宝小车 —— 核心控制
  *
  *   实现的要求：
  *     (2) 角度闭环：READY 状态原地保持车头方向，被拨动后自动回正
  *     (3) 循迹：6 路 PID 跟踪 18mm 黑线，丢线时用角度环直行穿越
  *     (4) 编码识别：编码区 36mm 宽线 -> 数断点（1/2/3/4）-> 停车声光 -> 继续
  *         出口识别到 4 个断点 -> 驶入出口区 -> 4 次声光 -> 停车
  *
  *   所有阈值都在下面「参数区」，现场按串口打印的数据调
  ******************************************************************************
  */

#include "bsp.h"

/* ==========================================================================
 *                              参数区（现场调这里）
 * ========================================================================== */

/* ---- 速度（-1000 ~ +1000）---- */
#define SPEED_BASE          620         /* 循迹基础速度 */
#define SPEED_MIN           380         /* 误差大时降到这个速度 */
#define SPEED_TURN          420         /* 原地转向速度 */
#define SPEED_SEARCH        380         /* 丢线搜索时的转向速度 */

/* 丢线后的持续搜索速度：保证两轮都在起转门槛之上（右轮还有 12% 补偿） */
#define SEARCH_L_RIGHT      620     /* 向右找：左轮快 */
#define SEARCH_R_RIGHT      470     /*           右轮慢 */
#define SEARCH_L_LEFT       470     /* 向左找：左轮慢 */
#define SEARCH_R_LEFT       720     /*           右轮快 */
#define SPEED_EXIT          520         /* 进出口区速度 */

/* ---- 循迹 PID（单位：PWM 增量 / 传感器序号）---- */
#define KP_LINE             80.0f
#define EDGE_BOOST          1.40f       /* 只有最边上一路看到线时的转向加成 */
#define KD_LINE             70.0f
#define LINE_LOST_MS        70          /* 全白超过 70ms 判定为丢线 */
#define LINE_LOST_MAX_MS    1500        /* 丢线超过 1.5s 停车报警 */

/* ---- 角度环 ---- */
#define KP_HEAD             4.2f
#define KD_HEAD             0.45f
#define HEAD_DEADBAND       2.0f        /* 误差小于 2° 不动，防止原地抖 */

/* ---- 编码区识别 ---- */
#define CODE_WIDE_MIN       3           /* 同时 >=3 路压黑线 = 36mm 宽线 */
#define CODE_WIDE_MS        20          /* 宽线持续 20ms 才确认进入编码区 */
#define CODE_DIP_MS         6           /* 白段持续 6ms 才算一个断点 */
#define CODE_END_MS         150         /* 黑线连续 150ms 没有新断点 = 编码结束 */
#define CODE_MAX_MS         3000        /* 编码区最长 3s，超时强制结束 */
#define CODE_COOLDOWN_MS    400         /* 结束后的冷却，防止重复触发 */

/* ---- 出口 ---- */
#define EXIT_FORWARD_MS     900         /* 识别出口后继续前进的毫秒数（约 250mm）*/

/* ---- 其它 ---- */
#define CTRL_PERIOD_MS      5           /* 控制周期 */
#define READY_TIMEOUT_MS    2000        /* 上电 2 秒后自动起步 */
#define DEBUG_MS            100         /* 串口调试打印周期 */
#define CAR_DEBUG           1           /* 1: 串口打印状态，调好后可改 0 */
#define FAULT_RESTART_MS    3000        /* FAULT 停车 3 秒后自动回到 READY，方便调试 */

/* ==========================================================================
 *                              状态机
 * ========================================================================== */
typedef enum
{
    ST_CALIB = 0,       /* 上电校准陀螺零偏 */
    ST_READY,           /* 原地保持方向，等起步 */
    ST_TRACK,           /* 循迹行驶 */
    ST_RESPOND,         /* 停车 + 声光响应 */
    ST_EXIT_ENTER,      /* 驶入出口区 */
    ST_DONE,            /* 停车结束 */
    ST_FAULT            /* 长时间丢线 */
} CarState;

static CarState s_state;

/* 姿态 */
static float s_yaw;             /* 积分航向，度，逆时针为正 */
static float s_yaw_target;
static float s_gz;              /* 当前 Z 轴角速度，°/s */

/* 循迹 */
static float s_err_last;
static float s_last_err;            /* 最后一次有效的误差，丢线时朝它那边找 */
static float s_err;             /* 最近一次偏差（丢线时保持用） */
static uint32_t s_t_lost;

/* 编码识别 */
static uint8_t  s_code_active;
static uint8_t  s_code_dips;
static uint8_t  s_code_dip_cntd;
static uint32_t s_t_wide, s_t_white, s_t_black, s_t_enter, s_t_code_end;

/* 计时与调试 */
static uint32_t s_t_last_ctrl;
static uint32_t s_t_last_dbg;
static uint32_t s_t_ready;
static uint32_t s_t_fault;
static uint8_t  s_started;

/* ==========================================================================
 *                              小工具
 * ========================================================================== */
static float fabsf_local(float v)
{
    return (v < 0.0f) ? -v : v;
}

static float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t popcount6(uint8_t v)
{
    uint8_t n = 0;
    while (v)
    {
        n += (uint8_t)(v & 1U);
        v >>= 1;
    }
    return n;
}

/* ==========================================================================
 *                          循迹：把 bitmask 换成偏差
 *   返回值：-2.5(最左) ~ +2.5(最右)，ERR_LOST 表示全白
 * ========================================================================== */
#define ERR_LOST    (99.0f)

static const float s_weight[5] = { -2.0f, -1.0f, 0.0f, 1.0f, 2.0f };

static float line_error(uint8_t m)
{
    float sum = 0.0f;
    uint8_t i, n = 0;

    for (i = 0; i < 5; i++)
    {
        if (m & (uint8_t)(1U << i))
        {
            sum += s_weight[i];
            n++;
        }
    }
    if (n == 0) return ERR_LOST;
    return sum / (float)n;
}

/* ==========================================================================
 *                          编码区断点检测
 *   返回：0 = 还在检测 / 没检测；1~4 = 识别完成，点数
 * ========================================================================== */
static void code_reset(void)
{
    s_code_active  = 0;
    s_code_dips    = 0;
    s_code_dip_cntd = 0;
    s_t_wide = 0;
    s_t_white = 0;
    s_t_black = 0;
    s_t_enter = 0;
}

static uint8_t code_update(uint8_t m, uint32_t now)
{
    uint8_t n;

    /* ---------- 还没进编码区：找 36mm 宽线 ---------- */
    if (!s_code_active)
    {
        if ((now - s_t_code_end) < CODE_COOLDOWN_MS)
        {
            return 0;                       /* 冷却中 */
        }

        n = popcount6(m);
        /* 宽线：至少 3 路压黑，且中间两路必须有一路压着（排除转角误判） */
        if (n >= CODE_WIDE_MIN && (m & 0x0C))
        {
            if (s_t_wide == 0) s_t_wide = now;
            else if ((now - s_t_wide) >= CODE_WIDE_MS)
            {
                s_code_active = 1;
                s_code_dips   = 0;
                s_t_enter     = now;
                s_t_wide      = 0;
                s_t_white     = 0;
                s_t_black     = now;
                UART_Printf("[CODE] enter zone\r\n");
            }
        }
        else
        {
            s_t_wide = 0;
        }
        return 0;
    }

    /* ---------- 编码区内 ---------- */
    if (m == 0x00)
    {
        /* 全白 = 断点 */
        if (s_t_white == 0)
        {
            s_t_white = now;
            s_t_black = 0;
        }
        else if (((now - s_t_white) >= CODE_DIP_MS) && (!s_code_dip_cntd))
        {
            s_code_dips++;
            s_code_dip_cntd = 1;
        }
    }
    else
    {
        s_t_white = 0;
        s_code_dip_cntd = 0;

        if (s_t_black == 0) s_t_black = now;

        /* 黑线持续够久 = 编码结束 */
        if (((now - s_t_black) >= CODE_END_MS) && (s_code_dips > 0))
        {
            s_code_active = 0;
            s_t_code_end  = now;
            s_code_dips   = (s_code_dips > 4) ? 4 : s_code_dips;
            UART_Printf("[CODE] done, dips=%d\r\n", s_code_dips);
            return s_code_dips;
        }
    }

    /* 超时保护 */
    if ((now - s_t_enter) >= CODE_MAX_MS)
    {
        s_code_active = 0;
        s_t_code_end  = now;
        if (s_code_dips == 0) return 0;
        s_code_dips = (s_code_dips > 4) ? 4 : s_code_dips;
        UART_Printf("[CODE] timeout, dips=%d\r\n", s_code_dips);
        return s_code_dips;
    }

    return 0;
}

/* ==========================================================================
 *                              角度环
 *   u > 0 表示需要向右转（顺时针），对应左轮前进、右轮后退
 * ========================================================================== */
static float heading_out(float kp, float kd)
{
    float e = s_yaw - s_yaw_target;         /* >0：车头偏左，需要右转 */
    return kp * e + kd * s_gz;
}

static void heading_hold(void)
{
    float u = heading_out(KP_HEAD, KD_HEAD);

    if (fabsf_local(u) < HEAD_DEADBAND)
    {
        Motor_Stop();
        return;
    }
    u = clampf(u, -SPEED_TURN, SPEED_TURN);
    Motor_Set((int16_t)u, (int16_t)(-u));
}

/* ==========================================================================
 *                              动作：声光响应
 * ========================================================================== */
static void action_respond(uint8_t n)
{
    uint8_t i;

    Motor_Stop();

    for (i = 0; i < n; i++)
    {
        LED1_Set(1);
        Buzzer_Set(1);
        BSP_DelayMs(120);
        LED1_Set(0);
        Buzzer_Set(0);
        BSP_DelayMs(180);
    }

    /* 保证总停车时间 >= 1.0s */
    BSP_DelayMs(1400);
}

/* ==========================================================================
 *                              初始化
 * ========================================================================== */
static void dumb_delay(uint32_t loops)
{
    volatile uint32_t i;
    for (i = 0; i < loops; i++)
    {
    }
}

/* 用蜂鸣器报状态：不依赖 LED，也不依赖 BSP_Millis */
static void beep_n(uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        Buzzer_Set(1);
        dumb_delay(2600000UL);
        Buzzer_Set(0);
        dumb_delay(2600000UL);
    }
}

void Car_Init(void)
{
    BSP_Init();             /* TIM4 时基，必须第一个 */
    LED_Init();
    Buzzer_Init();
    UART_Init(UART_BAUD);
    Motor_Init();
    Track_Init();

    BSP_DelayMs(100);
    UART_Printf("\r\n\r\n===== G-TASK TREASURE CAR =====\r\n");

    /* 上电自检 */
    LED1_Set(1); BSP_DelayMs(200); LED1_Set(0);
    Buzzer_Set(1); BSP_DelayMs(100); Buzzer_Set(0);

    if (IMU_Init() == 0)
    {
        UART_Printf("[IMU] OK\r\n");
    }
    else
    {
        UART_Printf("[IMU] FAIL - check VCC/GND/SCL/SDA/ADO\r\n");
    }

    /* 陀螺校准：此时必须静止 */
    UART_Printf("[IMU] calibrating, keep still ...\r\n");
    LED2_Set(1);
    IMU_Calibrate();
    LED2_Set(0);
    UART_Printf("[IMU] calibrated\r\n");

    s_yaw        = 0.0f;
    s_yaw_target = 0.0f;
    s_err_last   = 0.0f;
    s_last_err   = 0.0f;
    s_err        = 0.0f;
    s_t_lost     = 0;
    s_t_code_end = 0;
    s_started    = 0;
    code_reset();

    s_state        = ST_READY;
    s_t_ready      = BSP_Millis();
    s_t_last_ctrl  = BSP_Millis();
    s_t_last_dbg   = BSP_Millis();

    UART_Printf("[STATE] READY - holding heading, start in %d ms\r\n", READY_TIMEOUT_MS);
}

/* ==========================================================================
 *                              对外接口
 * ========================================================================== */
float Car_GetYaw(void)          { return s_yaw; }
void  Car_SetYaw(float y)       { s_yaw = y; }
float Car_GetGz(void)           { return s_gz;  }
int16_t Car_GetLastError(void)  { return (int16_t)(s_err * 10.0f); }

/* ==========================================================================
 *                              主循环
 * ========================================================================== */
void Car_Loop(void)
{
    uint32_t now;
    uint32_t dt_ms;
    uint8_t  mask;
    uint8_t  code;
    float    dt, err, steer, base;
    int16_t  left, right;

    now = BSP_Millis();
    if ((now - s_t_last_ctrl) < CTRL_PERIOD_MS) return;

    dt_ms = now - s_t_last_ctrl;
    s_t_last_ctrl = now;
    if (dt_ms > 50U) dt_ms = 50U;       /* 阻塞（声光响应）后保护，防止积分跳变 */
    dt = (float)dt_ms / 1000.0f;

    /* ---------- 采传感器 ---------- */
    s_gz  = IMU_ReadGyroZ();
    s_yaw += s_gz * dt;                 /* 角速度积分成角度 */
    mask   = Track_ReadMask();

    /* ---------- 串口调试 ---------- */
#if CAR_DEBUG
    if ((now - s_t_last_dbg) >= DEBUG_MS)
    {
        s_t_last_dbg = now;
        UART_Printf("st=%d mask=%x yaw=%d gz=%d err=%d\r\n",
                    (int)s_state, (unsigned)mask,
                    (int)s_yaw, (int)(s_gz * 10.0f), (int)(s_err * 10.0f));
    }
#endif

    /* ================= 状态机 ================= */
    switch (s_state)
    {
    /* ---------------- 原地保持方向（要求 2）---------------- */
    case ST_READY:
        heading_hold();

        /* 收到串口任意字符，或超时，就起步 */
        if (UART_HasData())
        {
            (void)UART_GetChar();
            s_started = 1;
        }
        if ((now - s_t_ready) > READY_TIMEOUT_MS) s_started = 1;

        if (s_started)
        {
            s_yaw_target = s_yaw;       /* 以当前车头方向作为行驶基准 */
            s_err_last   = 0.0f;
    s_last_err   = 0.0f;
            s_t_lost     = 0;
            code_reset();
            s_state = ST_TRACK;
            UART_Printf("[STATE] TRACK\r\n");
            Buzzer_Set(1); BSP_DelayMs(60); Buzzer_Set(0);
        }
        break;

    /* ---------------- 循迹行驶 ---------------- */
    case ST_TRACK:
    {
        code = code_update(mask, now);

        /* 识别到编码：1~3 = 藏宝点，4 = 出口 */
        if (code == 4)
        {
            Motor_Stop();
            s_state = ST_EXIT_ENTER;
            s_t_enter = now;
            UART_Printf("[STATE] EXIT detected, entering zone\r\n");
            break;
        }
        else if (code > 0)
        {
            Motor_Stop();
            UART_Printf("[STATE] RESPOND %d\r\n", (int)code);
            action_respond(code);
            s_t_last_ctrl = BSP_Millis();   /* 阻塞结束，重置控制节拍 */
            code_reset();
            s_t_lost = 0;
            s_err_last = 0.0f;
            s_state = ST_TRACK;
            UART_Printf("[STATE] TRACK again\r\n");
            break;
        }

        err = line_error(mask);

        if (err >= ERR_LOST)
        {
            /* 全白：断点、无循迹区、或者真的丢线 */
            if (s_code_active)
            {
                /* 编码区里的断点，正常通过，保持直行 */
                Motor_Set(SPEED_BASE, SPEED_BASE);
            }
            else
            {
                if (s_t_lost == 0) s_t_lost = now;

                if ((now - s_t_lost) < LINE_LOST_MAX_MS)
                {
                    /* 丢线：朝「最后一次看到线的方向」硬转，把线抢回来 */
                    if (s_last_err >= 0.0f)
                        Motor_Set(SPEED_BASE + SPEED_SEARCH, SPEED_BASE - SPEED_SEARCH);
                    else
                        Motor_Set(SPEED_BASE - SPEED_SEARCH, SPEED_BASE + SPEED_SEARCH);
                }
                else
                {
                    /* 传感器不稳时永不停死：保持低速朝最后方向搜索，等待重新捕获黑线 */
                    if (s_last_err >= 0.0f)
                    {
                        Motor_Set(SEARCH_L_RIGHT, SEARCH_R_RIGHT);
                    }
                    else
                    {
                        Motor_Set(SEARCH_L_LEFT, SEARCH_R_LEFT);
                    }
                }
            }
            break;
        }

        s_t_lost = 0;
        s_last_err = err;

        /* PID（D 项限幅，防止丢线后重新找到线时转向突跳）*/
        {
            float de = err - s_err_last;
            if (de >  2.0f) de =  2.0f;
            if (de < -2.0f) de = -2.0f;
            steer = KP_LINE * err + KD_LINE * de;
        }

        /* 边缘加强：只有最左(0x01)或最右(0x10)一路看到线 -> 已偏到极限，再加一把力 */
        if ((mask == 0x01) || (mask == 0x10))
        {
            steer *= EDGE_BOOST;
        }
        s_err_last = err;
        s_err      = err;

        /* 误差大时自动减速 */
        base = SPEED_BASE - fabsf_local(err) * 55.0f;
        if (base < SPEED_MIN) base = SPEED_MIN;

        left  = (int16_t)clampf(base + steer, -MOTOR_MAX, MOTOR_MAX);
        right = (int16_t)clampf(base - steer, -MOTOR_MAX, MOTOR_MAX);

        /* FORWARD_ONLY: 不允许倒转，负值一律钳到 0，转向靠内侧轮减速 */
#if (FORWARD_ONLY == 1)
        if (left  < 0) left  = 0;
        if (right < 0) right = 0;
#endif
#if (STEER_INVERT == 1)
        Motor_Set(right, left);          /* 左右交换 = 转向反相 */
#else
        Motor_Set(left, right);
#endif
        break;
    }

    /* ---------------- 驶入出口区 ---------------- */
    case ST_EXIT_ENTER:
        if ((now - s_t_enter) < EXIT_FORWARD_MS)
        {
            Motor_Set(SPEED_EXIT, SPEED_EXIT);
        }
        else
        {
            Motor_Stop();
            BSP_DelayMs(300);
            action_respond(4);
            s_t_last_ctrl = BSP_Millis();              /* 4 次声光脉冲 */
            s_state = ST_DONE;
            UART_Printf("[STATE] DONE\r\n");
        }
        break;

    /* ---------------- 结束 ---------------- */
    case ST_DONE:
        Motor_Stop();
        LED1_Set(1);
        break;

    /* ---------------- 故障 ---------------- */
    case ST_FAULT:
        Motor_Stop();
        if ((now - s_t_fault) > FAULT_RESTART_MS)   /* 调试用：超时自动重新开始 */
        {
            s_t_ready = now;
            s_started = 0;
            code_reset();
            s_state = ST_READY;
            UART_Printf("[STATE] auto restart\r\n");
        }
        if (UART_HasData())
        {
            (void)UART_GetChar();
            s_t_ready = now;
            s_started = 0;
            code_reset();
            s_state = ST_READY;
            UART_Printf("[STATE] back to READY\r\n");
        }
        break;

    case ST_CALIB:
    default:
        Motor_Stop();
        break;
    }


#if (STATE_BEEP == 1)
    /* 模式 1：READY 响 1 声，FAULT 响 3 声，TRACK 不响 */
    {
        static uint32_t s_t_beep = 0;
        if ((now - s_t_beep) >= 2000U)
        {
            s_t_beep = now;
            if (s_state == ST_READY)
            {
                beep_n(1);
            }
            else if (s_state == ST_FAULT)
            {
                beep_n(3);
            }
        }
    }
#elif (STATE_BEEP == 3)
    /* 模式 3：响几声 = 当前状态编号
         1 声 = READY（等起步）
         2 声 = TRACK（在循迹，此时车应该会走）
         4 声 = FAULT（丢线停车）
         5 声 = 其它状态 */
    {
        static uint32_t s_t_beep3 = 0;
        if ((now - s_t_beep3) >= 2500U)
        {
            s_t_beep3 = now;

            if (s_state == ST_READY)
            {
                beep_n(1);
            }
            else if (s_state == ST_TRACK)
            {
                beep_n(2);
            }
            else if (s_state == ST_FAULT)
            {
                beep_n(4);
            }
            else
            {
                beep_n(5);
            }
        }
    }
#elif (STATE_BEEP == 2)
    /* 模式 2：响几声 = 当前有几路看到黑线（0 路则急促短响 3 下） */
    {
        static uint32_t s_t_beep2 = 0;
        if ((now - s_t_beep2) >= 2000U)
        {
            uint8_t cnt = popcount6(mask);
            s_t_beep2 = now;

            if (cnt == 0U)
            {
                beep_n(3);
            }
            else
            {
                beep_n(cnt);
            }
        }
    }
#endif

    /* ---------------- 状态指示灯（不用串口也能看出程序在哪一步）---------------- */
    {
        uint8_t blink = (uint8_t)((now / 120) & 1);

        switch (s_state)
        {
        case ST_READY:                         /* 慢闪：等起步，此时不动是正常的 */
            LED1_Set((uint8_t)((now / 400) & 1));
            LED2_Set(0);
            break;

        case ST_TRACK:                         /* LED1 常亮 = 在循迹 */
            LED1_Set(1);
            LED2_Set((mask != 0) ? 1 : 0);     /* LED2 = 有没有看到黑线 */
            break;

        case ST_RESPOND:                       /* 声光响应中 */
            LED1_Set(1);
            LED2_Set(1);
            break;

        case ST_FAULT:                         /* 两个灯一起快闪 = 丢线故障停车 */
            LED1_Set(blink);
            LED2_Set(blink);
            break;

        case ST_DONE:
            LED1_Set(1);
            LED2_Set(1);
            break;

        default:
            break;
        }
    }
}
