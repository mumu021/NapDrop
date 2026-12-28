/**
 * @file    napdrop_core.c
 * @brief   坠梦卵石 (NapDrop) 核心嵌入式算法 — 适用于 CH32V203F6P6
 * @details 包含:
 *          1. 50Hz LIS2DH12 三轴实时滤波: 提取 4~15Hz 生理性肌颤 RMS、宏观晃动幅值与重力倾角
 *          2. 三模态 N1 入睡肌张力骤降状态机 (微颤静默 + 双面 PCB 握持电容松弛 + 倾角微滚)
 *          3. 0832 线性马达 (LRA) TIM1 互补 H 桥免专用芯片渐强唤醒 & 6次/分呼吸引导包络生成器
 *
 * 主机端编译自测:
 *   cc -O2 -Wall -Wextra -Werror -DHOST_UNIT_TEST napdrop_core.c -lm -o /tmp/napdrop_test && /tmp/napdrop_test
 */

#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define ND_ACC_FS_HZ            50.0f
#define ND_LRA_FREQ_HZ          175.0f      /* LD0832 实测机械谐振频率 (Hz) */
#define ND_PI                   3.14159265358979323846f
#define ND_HARD_CAP_SEC         (35 * 60)   /* 绝对安全兜底上限: 35 分钟绝不误事 */
#define ND_TREMOR_WIN           15          /* 15 秒微颤滑窗 */

typedef enum {
    ND_MODE_NASA_15M = 0,       /* 真实入睡后睡满 15 分钟黄金浅睡唤醒 (冰蓝光) */
    ND_MODE_EDISON_N1,          /* 爱迪生灵感模式: N1 停留 45 秒即温柔唤醒 (柔紫光) */
    ND_MODE_SILENT_25M,         /* 桌面静音 25 分钟无声番茄钟 (柔绿光) */
} NapDropMode;

typedef enum {
    ND_STATE_CALIBRATING = 0,   /* 0~25s 学习个人握持基线 */
    ND_STATE_BREATH_PACING,     /* 前 3 分钟掌心 6 次/分呼吸引导 + 监测布防 */
    ND_STATE_WATCHING_N1,       /* 静默监测 Stage N1 肌张力骤降 */
    ND_STATE_SLEEP_COUNTDOWN,   /* 已锁定真实入睡时刻, 精准倒计时浅睡 */
    ND_STATE_WAKING_SOFT,       /* 0 dB 渐强线性马达掌心唤醒中 */
} NapDropStateEnum;

/* ======================== 1. 50Hz LIS2DH12 加速度特征提取器 ======================== */
typedef struct {
    float g_lp[3];              /* 0.5Hz 低通追踪重力矢量 */
    float hp_prev_x;            /* 4Hz 高通提取 4~15Hz 生理微颤 */
    float hp_prev_y;
    float bp_lp;                /* 15Hz 低通抑噪 */

    uint16_t sample_cnt;
    float tremor_sq_sum;
    float macro_max_mg;
    float gx_sum, gy_sum, gz_sum;
} AccFeatureExtractor;

typedef struct {
    float tremor_mg;            /* 4~15 Hz 生理性肌颤 RMS (mg) */
    float macro_move_mg;        /* 1 秒内最大动态晃动 (mg) */
    float tilt_deg;             /* 相对竖直/参考重力轴的倾角变化 (deg) */
} AccSecondSummary;

void nd_acc_init(AccFeatureExtractor *ex) {
    memset(ex, 0, sizeof(*ex));
    ex->g_lp[2] = 1000.0f;      /* 初始假设 Z 轴朝上 1000 mg */
}

/**
 * @brief 每 20ms (50Hz) 喂入一帧 LIS2DH12 三轴加速度 (单位: mg)
 * @return 每满 50 点 (1 秒) 返回 true 并输出聚合特征 summary
 */
bool nd_acc_push_50hz(
    AccFeatureExtractor *ex,
    float ax_mg, float ay_mg, float az_mg,
    AccSecondSummary *out_summary
) {
    /* 1) 追踪低频重力分量 (alpha ≈ 0.06 @ 50Hz => fc ≈ 0.5Hz) */
    const float a_g = 0.06f;
    ex->g_lp[0] += a_g * (ax_mg - ex->g_lp[0]);
    ex->g_lp[1] += a_g * (ay_mg - ex->g_lp[1]);
    ex->g_lp[2] += a_g * (az_mg - ex->g_lp[2]);

    /* 2) 扣除重力求动态加速度模长 (合加速度去直流) */
    float dx = ax_mg - ex->g_lp[0];
    float dy = ay_mg - ex->g_lp[1];
    float dz = az_mg - ex->g_lp[2];
    float dyn_signed = dx + dy + dz;
    float dyn_mag = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dyn_mag > ex->macro_max_mg) {
        ex->macro_max_mg = dyn_mag;
    }

    /* 3) 4~15 Hz 带通滤波器提取手部神经肌肉生理微颤 */
    /* 高通 fc ≈ 4Hz @ 50Hz: alpha_hp = 0.665 */
    float hp = 0.665f * (ex->hp_prev_y + dyn_signed - ex->hp_prev_x);
    ex->hp_prev_x = dyn_signed;
    ex->hp_prev_y = hp;
    /* 低通 fc ≈ 15Hz @ 50Hz: alpha_lp = 0.653 */
    ex->bp_lp += 0.653f * (hp - ex->bp_lp);

    ex->tremor_sq_sum += ex->bp_lp * ex->bp_lp;
    ex->gx_sum += ex->g_lp[0];
    ex->gy_sum += ex->g_lp[1];
    ex->gz_sum += ex->g_lp[2];
    ex->sample_cnt++;

    if (ex->sample_cnt >= 50) {
        out_summary->tremor_mg = sqrtf(ex->tremor_sq_sum / 50.0f);
        out_summary->macro_move_mg = ex->macro_max_mg;

        float gx = ex->gx_sum / 50.0f;
        float gy = ex->gy_sum / 50.0f;
        float gz = ex->gz_sum / 50.0f;
        float gnorm = sqrtf(gx * gx + gy * gy + gz * gz) + 1e-6f;
        float cos_th = gz / gnorm;
        if (cos_th < -1.0f) cos_th = -1.0f;
        if (cos_th >  1.0f) cos_th =  1.0f;
        out_summary->tilt_deg = acosf(cos_th) * (180.0f / ND_PI);

        ex->sample_cnt = 0;
        ex->tremor_sq_sum = 0.0f;
        ex->macro_max_mg = 0.0f;
        ex->gx_sum = ex->gy_sum = ex->gz_sum = 0.0f;
        return true;
    }
    return false;
}

/* ======================== 2. 三模态入睡状态机 ======================== */
typedef struct {
    NapDropMode mode;
    NapDropStateEnum state;
    uint32_t elapsed_sec;
    int32_t detected_onset_sec;
    uint32_t wake_start_sec;

    /* 自适应清醒基线 */
    float cal_finger_sum;
    float cal_tilt_sum;
    float cal_tremor_sum;
    uint16_t cal_cnt;

    float c_finger_base;
    float tilt_base;
    float tremor_base;

    /* 滑动窗口与防误触计数器 */
    float tremor_ring[ND_TREMOR_WIN];
    uint8_t tremor_pos;
    uint8_t tremor_filled;
    uint32_t still_sec;
    uint16_t atonia_hold_sec;
} NapDropFSM;

void nd_fsm_init(NapDropFSM *fsm, NapDropMode mode) {
    memset(fsm, 0, sizeof(*fsm));
    fsm->mode = mode;
    fsm->state = ND_STATE_CALIBRATING;
    fsm->detected_onset_sec = -1;
    fsm->c_finger_base = 26.0f;
    fsm->tremor_base = 6.0f;
}

/**
 * @brief 每秒调用一次, 喂入 LIS2DH12 1秒特征 + PCB 指腹电容 c_finger_pf
 */
NapDropStateEnum nd_fsm_tick_1hz(
    NapDropFSM *fsm,
    float tremor_mg,
    float macro_move_mg,
    float tilt_deg,
    float c_finger_pf
) {
    uint32_t t = fsm->elapsed_sec++;

    /* 静音番茄钟模式直接计时 25 分钟 */
    if (fsm->mode == ND_MODE_SILENT_25M) {
        if (t >= 25 * 60) {
            if (fsm->state != ND_STATE_WAKING_SOFT) {
                fsm->state = ND_STATE_WAKING_SOFT;
                fsm->wake_start_sec = t;
            }
        } else {
            fsm->state = ND_STATE_SLEEP_COUNTDOWN;
        }
        return fsm->state;
    }

    /* 绝对兜底安全上限 (35 分钟) */
    if (t >= ND_HARD_CAP_SEC) {
        if (fsm->state != ND_STATE_WAKING_SOFT) {
            fsm->state = ND_STATE_WAKING_SOFT;
            fsm->wake_start_sec = t;
        }
        return fsm->state;
    }

    if (fsm->state == ND_STATE_WAKING_SOFT) {
        return fsm->state;
    }

    /* 已捕获入睡时刻 -> 精准浅睡倒计时 */
    if (fsm->state == ND_STATE_SLEEP_COUNTDOWN) {
        uint32_t target = (fsm->mode == ND_MODE_EDISON_N1) ? 45u : (15u * 60u);
        if (t >= (uint32_t)fsm->detected_onset_sec + target) {
            fsm->state = ND_STATE_WAKING_SOFT;
            fsm->wake_start_sec = t;
        }
        return fsm->state;
    }

    /* Stage 0: 0~24s 学习个人清醒握持基线 */
    if (t < 25) {
        if (macro_move_mg < 15.0f && c_finger_pf > 10.0f) {
            fsm->cal_finger_sum += c_finger_pf;
            fsm->cal_tilt_sum   += tilt_deg;
            fsm->cal_tremor_sum += tremor_mg;
            fsm->cal_cnt++;
        }
        if (t == 24) {
            if (fsm->cal_cnt > 0) {
                fsm->c_finger_base = fsm->cal_finger_sum / (float)fsm->cal_cnt;
                fsm->tilt_base     = fsm->cal_tilt_sum   / (float)fsm->cal_cnt;
                fsm->tremor_base   = fsm->cal_tremor_sum / (float)fsm->cal_cnt;
            }
            fsm->state = ND_STATE_BREATH_PACING;
        }
        return fsm->state;
    }

    fsm->state = (t < 180) ? ND_STATE_BREATH_PACING : ND_STATE_WATCHING_N1;

    /* 清醒大幅度调整握姿 -> 清零静止计时并温和更新基线 (防手滑误触发!) */
    if (macro_move_mg > 16.0f) {
        fsm->still_sec = 0;
        fsm->atonia_hold_sec = 0;
        if (c_finger_pf > 14.0f) {
            fsm->c_finger_base = 0.6f * fsm->c_finger_base + 0.4f * c_finger_pf;
            fsm->tilt_base     = tilt_deg;
        }
        return fsm->state;
    }
    fsm->still_sec++;

    /* 更新 15 秒微颤滑窗均值 */
    fsm->tremor_ring[fsm->tremor_pos] = tremor_mg;
    fsm->tremor_pos = (uint8_t)((fsm->tremor_pos + 1) % ND_TREMOR_WIN);
    if (fsm->tremor_filled < ND_TREMOR_WIN) fsm->tremor_filled++;

    float tr_sum = 0.0f;
    for (uint8_t i = 0; i < fsm->tremor_filled; ++i) {
        tr_sum += fsm->tremor_ring[i];
    }
    float avg_tremor = tr_sum / (float)fsm->tremor_filled;

    /* 至少静心 60s 且 连续稳定 >= 20s 才布防 N1 检测 */
    if (t < 60 || fsm->still_sec < 20) {
        fsm->atonia_hold_sec = 0;
        return fsm->state;
    }

    float tr_thresh = 0.35f * fsm->tremor_base;
    if (tr_thresh < 1.7f) tr_thresh = 1.7f;
    if (tr_thresh > 2.3f) tr_thresh = 2.3f;

    bool cond_tremor = (avg_tremor < tr_thresh);
    float drop_ratio = (fsm->c_finger_base - c_finger_pf) / (fsm->c_finger_base > 1.0f ? fsm->c_finger_base : 1.0f);
    bool cond_grip   = (drop_ratio >= 0.22f);
    bool cond_tilt   = (fabsf(tilt_deg - fsm->tilt_base) >= 7.5f);

    int votes = (int)cond_tremor + (int)cond_grip + (int)cond_tilt;
    if (votes >= 2) {
        if (++fsm->atonia_hold_sec >= 15) {
            fsm->detected_onset_sec = (int32_t)(t - 15);
            fsm->state = ND_STATE_SLEEP_COUNTDOWN;
        }
    } else if (fsm->atonia_hold_sec >= 2) {
        fsm->atonia_hold_sec -= 2;
    } else {
        fsm->atonia_hold_sec = 0;
    }
    return fsm->state;
}

/* ======================== 3. 0832 线性马达 (LRA) 静音包络生成器 ======================== */
/**
 * @brief 计算当前时刻 TIM1 互补 H 桥的振幅包络 (0.0f ~ 1.0f)
 *        硬件层只需在 175Hz 谐振周期内以该占空比交替驱动 IN1/IN2 即可获得 Apple Taptic 般细腻静音震感!
 */
float nd_lra_envelope(const NapDropFSM *fsm, float subsec_ms) {
    if (fsm->state == ND_STATE_BREATH_PACING) {
        /* 6 次/分钟呼吸引导 (周期 10s: 0~4s 极柔和渐强吸气, 4~10s 渐弱呼气, 最大振幅仅 18% 绝不吵人!) */
        float phase_s = (float)(fsm->elapsed_sec % 10) + (subsec_ms * 0.001f);
        if (phase_s < 4.0f) {
            return 0.18f * (0.5f - 0.5f * cosf(ND_PI * phase_s / 4.0f));
        }
        return 0.18f * (0.5f + 0.5f * cosf(ND_PI * (phase_s - 4.0f) / 6.0f));
    }

    if (fsm->state == ND_STATE_WAKING_SOFT) {
        /* 0 dB 温柔渐强唤醒: 8 秒线性爬坡 (12% -> 90%) + 1.2s 心跳双拍脉冲, 温柔且绝不惊吓! */
        float dt = (float)(fsm->elapsed_sec - fsm->wake_start_sec) + (subsec_ms * 0.001f);
        float ramp = 0.12f + 0.78f * (dt < 8.0f ? (dt / 8.0f) : 1.0f);
        float cycle = fmodf(dt, 1.2f);
        /* 心跳双拍: [0.0~0.18s] + [0.30~0.48s] */
        if ((cycle < 0.18f) || (cycle >= 0.30f && cycle < 0.48f)) {
            return ramp;
        }
        return 0.0f;
    }

    return 0.0f;
}

/* ======================== 主机端自测 ======================== */
#ifdef HOST_UNIT_TEST
#include <stdio.h>

int main(void) {
    /* 1) 测试 50Hz 滤波器对 10Hz 生理微颤的提取灵敏度 */
    AccFeatureExtractor ex;
    nd_acc_init(&ex);
    AccSecondSummary sum_awake = {0}, sum_sleep = {0};
    for (int i = 0; i < 100; ++i) {
        float t = (float)i / ND_ACC_FS_HZ;
        float trem = 9.0f * sinf(2.0f * ND_PI * 10.0f * t); /* 10Hz 清醒肌颤 */
        nd_acc_push_50hz(&ex, trem, 0.0f, 1000.0f, &sum_awake);
    }
    for (int i = 0; i < 100; ++i) {
        nd_acc_push_50hz(&ex, 0.5f, -0.5f, 1000.0f, &sum_sleep);
    }

    /* 2) 测试完整午休状态机 (10 分钟后进入 N1 -> 应于 10+15=25 分钟处唤醒) */
    NapDropFSM fsm;
    nd_fsm_init(&fsm, ND_MODE_NASA_15M);
    int wake_t = -1;
    for (int s = 0; s < 2000; ++s) {
        bool asleep = (s >= 600);
        float tr = asleep ? 1.1f : 6.8f;
        float mac = (!asleep && s % 50 == 0 && s < 550) ? 24.0f : 1.0f;
        float tilt = asleep ? 14.0f : 0.5f;
        float cf = asleep ? 15.0f : 28.0f;
        NapDropStateEnum st = nd_fsm_tick_1hz(&fsm, tr, mac, tilt, cf);
        if (st == ND_STATE_WAKING_SOFT && wake_t < 0) {
            wake_t = s;
        }
    }

    /* 验证 0832 LRA 8 秒渐强心跳包络 (刚唤醒第 0.05s 轻柔起步 vs 8.45s 爬坡峰值) */
    fsm.elapsed_sec = fsm.wake_start_sec;
    float env_start = nd_lra_envelope(&fsm, 50.0f);
    fsm.elapsed_sec = fsm.wake_start_sec + 8;
    float env_peak  = nd_lra_envelope(&fsm, 450.0f); /* 8.45 % 1.2 = 0.05s 处于心跳第一拍内 */

    printf("NapDrop C99 固件核心主机自测:\n");
    printf("  [1] 50Hz 微颤滤波器: 清醒10Hz=%.2f mg | 入睡静默=%.2f mg\n",
           sum_awake.tremor_mg, sum_sleep.tremor_mg);
    printf("  [2] NASA_15M 全流程: 真入睡=600s | 检出=%ds (误差=%+ds) | 唤醒=%ds (精准浅睡=%ds)\n",
           fsm.detected_onset_sec, fsm.detected_onset_sec - 600,
           wake_t, wake_t - fsm.detected_onset_sec);
    printf("  [3] LRA 0832 渐强心跳包络: 起步(0.05s)=%.2f -> 满幅(8.45s)=%.2f\n", env_start, env_peak);
    return 0;
}
#endif
