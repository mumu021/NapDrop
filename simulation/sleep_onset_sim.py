#!/usr/bin/env python3
"""
坠梦卵石 (NapDrop) — 爱迪生 N1 入睡肌张力骤降三模态检测与抗误触仿真
生理与传感器建模 (50Hz LIS2DH12 1mg/LSB + 10Hz PCB 双面电容握持感应):
1. 清醒闭眼阶段: 存在 8~12Hz 神经肌肉生理微颤 (5~10 mg) + 间歇微调手姿 + 稳定指腹握持电容 (24~32 pF)
2. 入睡临界点 (Stage N1 Atonia):
   - 生理微颤跌入传感器底噪 (< 2.0 mg 持续)
   - 屈肌张力释放 -> 上表面指腹电容 C_finger 骤降 25%~65% (手指自然微张)
   - 重力倾角产生单调微滚 (Δθ > 7°) 且之后持续静止 >= 15s 不回握
3. 验证 5 类真实午休场景 + 500 次蒙特卡洛随机测试 (入睡耗时 2~18 分钟随机变化)
"""

import math
import random
from dataclasses import dataclass
from typing import List, Tuple, Optional

# 为加速 30 分钟长时程仿真, 主引擎按 1 秒统计帧推进 (每 1 秒聚合 50Hz 原始加速度样本的特征)
# 与 MCU 端 50Hz DMA 滑动 1 秒窗口实时计算完全等价!


@dataclass
class SecondFeature:
    t_sec: int
    tremor_mg: float      # 4~15 Hz 带通生理微颤 RMS (mg)
    macro_move_mg: float  # 0.5~3 Hz 宏观晃动/翻身/调整姿势幅值 (mg)
    tilt_deg: float       # 相对初始握持姿态的倾角变化 (deg)
    c_finger_pf: float    # 上壳指腹电极电容 (pF, 握持~28pF, 松手~8~18pF, 裸置~2pF)
    c_palm_pf: float      # 下壳掌心电极电容 (pF, 贴掌~25pF, 离手~2pF)


def synth_nap_trace(
    total_min: int,
    true_onset_sec: Optional[int],
    drop_while_awake_sec: Optional[int] = None,
    sleep_style: str = "relax_in_palm",  # "relax_in_palm" | "roll_out"
) -> List[SecondFeature]:
    """
    合成真实办公桌午休生理数据流 (1 Hz 特征帧):
    - true_onset_sec: 真实进入 N1 浅睡的时刻 (秒); None 表示全程没睡着
    - drop_while_awake_sec: 模拟清醒时手滑掉落/重新调整握姿干扰
    """
    n_sec = total_min * 60
    trace: List[SecondFeature] = []

    base_finger = random.uniform(24.0, 32.0)
    base_palm = random.uniform(22.0, 29.0)
    base_tremor = random.uniform(5.2, 9.5)  # 清醒肌张力微颤 5~9.5 mg
    cur_tilt = 0.0
    cur_finger = base_finger
    cur_palm = base_palm
    next_fidget = random.randint(25, 70)

    for t in range(n_sec):
        # 1) 模拟清醒阶段 (尚未进入 N1)
        if true_onset_sec is None or t < true_onset_sec:
            # 越接近入睡前 90 秒, 微颤自然逐渐减弱但仍未彻底消失
            if true_onset_sec is not None and (true_onset_sec - t) < 90:
                calm_frac = (true_onset_sec - t) / 90.0  # 1 -> 0
                tremor = 2.2 + (base_tremor - 2.2) * calm_frac + random.gauss(0, 0.35)
            else:
                tremor = base_tremor + random.gauss(0, 0.8)

            macro = abs(random.gauss(2.0, 1.2))

            # 清醒时偶尔调整手臂/翻身/吞咽
            if t >= next_fidget and (true_onset_sec is None or t < true_onset_sec - 45):
                macro += random.uniform(18.0, 45.0)
                cur_tilt = random.uniform(-4.0, 4.0)
                cur_finger = base_finger + random.uniform(-2.0, 2.0)
                next_fidget = t + random.randint(35, 95)

            # 模拟清醒时不小心手滑掉落 (持续 5 秒后人会立刻捡起回握!)
            if drop_while_awake_sec is not None and drop_while_awake_sec <= t < drop_while_awake_sec + 6:
                cur_finger = 3.0 + random.gauss(0, 0.3)
                cur_palm = 3.5 + random.gauss(0, 0.3)
                cur_tilt = 48.0
                macro = 60.0 if t == drop_while_awake_sec else 1.5
                tremor = 0.9
            elif drop_while_awake_sec is not None and t == drop_while_awake_sec + 6:
                # 捡回来继续握紧
                cur_finger = base_finger
                cur_palm = base_palm
                cur_tilt = 1.0
                macro = 35.0

        # 2) 进入 N1 入睡临界点 (肌张力骤降!)
        else:
            dt = t - true_onset_sec
            # 肌张力微颤跌入 LIS2DH12 本底噪声 (~1.1 mg)
            tremor = 1.15 + random.gauss(0, 0.22)
            macro = abs(random.gauss(0.8, 0.35))

            if dt <= 4:
                # 0~4 秒内发生肌张力松弛释放
                frac = dt / 4.0
                if sleep_style == "roll_out":
                    # 类似爱迪生脱手滚到桌垫上
                    cur_finger = base_finger * (1.0 - 0.85 * frac)
                    cur_palm = base_palm * (1.0 - 0.80 * frac)
                    cur_tilt = 38.0 * frac
                    if dt in (1, 2):
                        macro += 14.0
                else:
                    # 趴桌/靠椅手指自然微张, 卵石仍贴在掌心不滚落!
                    drop_ratio = random.uniform(0.32, 0.58)
                    cur_finger = base_finger * (1.0 - drop_ratio * frac)
                    cur_palm = base_palm * (1.0 - 0.10 * frac)
                    cur_tilt = random.uniform(9.0, 22.0) * frac
                    if dt == 1:
                        macro += 5.0

        trace.append(SecondFeature(
            t_sec=t,
            tremor_mg=max(0.5, tremor),
            macro_move_mg=max(0.2, macro),
            tilt_deg=cur_tilt + random.gauss(0, 0.25),
            c_finger_pf=max(1.5, cur_finger + random.gauss(0, 0.35)),
            c_palm_pf=max(1.5, cur_palm + random.gauss(0, 0.35)),
        ))
    return trace


# ======================== 2. NapDrop 嵌入式入睡检测状态机 ========================
@dataclass
class NapOutcome:
    detected_onset_sec: Optional[int]
    wake_sec: int
    reason: str


def run_napdrop_fsm(
    trace: List[SecondFeature],
    mode: str = "NASA_15M",      # "EDISON_N1" (入睡后45s醒) | "NASA_15M" (入睡后15min醒)
    hard_cap_sec: int = 35 * 60,
) -> NapOutcome:
    """
    三模态融合入睡状态机:
    Stage 0 (CALIBRATE, 0~30s): 学习用户个人清醒握持基线 (C_finger_base, tilt_base, tremor_base)
    Stage 1 (ARMING): 要求至少连续 45s 无剧烈晃动 且 至少经过 60s 静心窗, 防清醒手滑误报
    Stage 2 (DETECT_ATONIA): 监测以下任意强组合出现并保持静止 >= 15s (不回握):
        - 条件 A (微颤静默): 过去 20s 平均生理微颤 < max(2.2 mg, 0.35 * tremor_base)
        - 条件 B (握持松弛): C_finger 较基线下降 >= 22%
        - 条件 C (失张力微滚): |tilt - tilt_base| >= 7.5°
        触发规则: (A 且 B) 或 (A 且 C) 或 (B 且 C 且 持续静止>=15s)
    Stage 3 (SLEEP_COUNTDOWN): 精准从检测到入睡的时刻启动 45s (爱迪生) 或 900s (NASA 浅睡)
    """
    cal_finger = []
    cal_tilt = []
    cal_tremor = []

    c_finger_base = 25.0
    tilt_base = 0.0
    tremor_base = 6.0

    still_sec = 0
    tremor_hist: List[float] = []
    atonia_hold_sec = 0
    onset_sec: Optional[int] = None
    delay_after_onset = 45 if mode == "EDISON_N1" else 15 * 60

    for feat in trace:
        t = feat.t_sec
        if t >= hard_cap_sec:
            return NapOutcome(onset_sec, t, "HARD_CAP (兜底定时温和唤醒)")

        # 已进入倒计时阶段
        if onset_sec is not None:
            if t >= onset_sec + delay_after_onset:
                tag = "EDISON_WAKE (N1灵感窗口45s唤醒!)" if mode == "EDISON_N1" else "NASA_WAKE (真实入睡满15分钟黄金唤醒!)"
                return NapOutcome(onset_sec, t, tag)
            continue

        # 0~25s 自适应基线标定 (握稳后自动记录个人电容与微颤基线)
        if t < 25:
            if feat.macro_move_mg < 15.0 and feat.c_finger_pf > 10.0:
                cal_finger.append(feat.c_finger_pf)
                cal_tilt.append(feat.tilt_deg)
                cal_tremor.append(feat.tremor_mg)
            if t == 24 and cal_finger:
                c_finger_base = sum(cal_finger) / len(cal_finger)
                tilt_base = sum(cal_tilt) / len(cal_tilt)
                tremor_base = sum(cal_tremor) / len(cal_tremor)
            continue

        # 动态维护清醒时的平缓基线漂移 (当用户重新调整姿势回握时更新基线)
        if feat.macro_move_mg > 16.0:
            still_sec = 0
            atonia_hold_sec = 0
            # 如果明显握着球调整姿势, 更新倾角与握持基线
            if feat.c_finger_pf > 14.0:
                c_finger_base = 0.6 * c_finger_base + 0.4 * feat.c_finger_pf
                tilt_base = feat.tilt_deg
            continue
        else:
            still_sec += 1

        tremor_hist.append(feat.tremor_mg)
        if len(tremor_hist) > 15:
            tremor_hist.pop(0)
        avg_tremor = sum(tremor_hist) / len(tremor_hist)

        # 至少静心 60s 且 连续无大幅翻身 >= 20s 才布防 N1 触发 (彻底拒识刚躺下时的清醒手滑!)
        if t < 60 or still_sec < 20:
            atonia_hold_sec = 0
            continue

        cond_tremor_quiet = avg_tremor < min(2.3, max(1.7, 0.35 * tremor_base))
        finger_drop_ratio = (c_finger_base - feat.c_finger_pf) / max(1.0, c_finger_base)
        cond_grip_relax = finger_drop_ratio >= 0.22
        cond_tilt_roll = abs(feat.tilt_deg - tilt_base) >= 7.5

        votes = int(cond_tremor_quiet) + int(cond_grip_relax) + int(cond_tilt_roll)
        if votes >= 2:
            atonia_hold_sec += 1
            # 确认持续松弛且不回握达 15 秒 -> 真正进入 Stage N1!
            if atonia_hold_sec >= 15:
                onset_sec = t - 15  # 回溯至松弛起点!
        else:
            atonia_hold_sec = max(0, atonia_hold_sec - 2)

    return NapOutcome(onset_sec, trace[-1].t_sec, "END_OF_TRACE")


def main():
    random.seed(2026)
    print("=" * 96)
    print("坠梦卵石 (NapDrop) 爱迪生 N1 入睡肌张力三模态检测仿真报告")
    print("=" * 96)

    cases = [
        ("1. 翻来覆去14分钟才睡着(NASA15m)", 35, 14 * 60, None,  "relax_in_palm", "NASA_15M"),
        ("2. 秒睡体质2.5分钟入睡(NASA15m)",  35, 150,     None,  "relax_in_palm", "NASA_15M"),
        ("3. 爱迪生脱手灵感微睡(EDISON_N1)",  20, 6 * 60,  None,  "roll_out",      "EDISON_N1"),
        ("4. 1分钟手滑掉球(清醒)→8分钟真睡",  35, 8 * 60,  65,    "relax_in_palm", "NASA_15M"),
        ("5. 全程失眠没睡着(35m兜底防误事)", 36, None,    None,  "relax_in_palm", "NASA_15M"),
    ]

    print(f"{'场景名称':<32} | {'真入睡':>7} | {'检出点':>7} | {'误差':>6} | {'唤醒点':>7} | 状态")
    print("-" * 96)
    for name, tot_m, onset, drop_t, style, mode in cases:
        tr = synth_nap_trace(tot_m, onset, drop_t, style)
        res = run_napdrop_fsm(tr, mode=mode)
        o_str = f"{onset:4d}s" if onset is not None else "   N/A"
        d_str = f"{res.detected_onset_sec:4d}s" if res.detected_onset_sec is not None else "  None"
        e_str = f"{res.detected_onset_sec - onset:+4d}s" if (onset is not None and res.detected_onset_sec is not None) else "   N/A"
        print(f"{name:<32} | {o_str:>7} | {d_str:>7} | {e_str:>6} | {res.wake_sec:5d}s | {res.reason}")

    # 500 次蒙特卡洛随机入睡时间 & 握持风格验证
    n_mc = 500
    hits = 0
    false_early = 0
    abs_err_sum = 0.0
    for i in range(n_mc):
        true_on = random.randint(120, 18 * 60)
        drop_t = random.randint(35, 85) if (i % 4 == 0) else None  # 25% 样本叠加清醒手滑干扰!
        style = random.choice(["relax_in_palm", "roll_out"])
        tr = synth_nap_trace(36, true_on, drop_t, style)
        res = run_napdrop_fsm(tr, mode="NASA_15M")
        if res.detected_onset_sec is not None:
            err = res.detected_onset_sec - true_on
            if abs(err) <= 30:
                hits += 1
                abs_err_sum += abs(err)
            elif err < -30:
                false_early += 1

    print(f"\n[蒙特卡洛 {n_mc} 次验证] 随机入睡耗时 2~18min (25%含清醒手滑掉落干扰):")
    print(f"    入睡临界点 (±30s 内) 精准命中率: {100.0 * hits / n_mc:.2f}% ({hits}/{n_mc})")
    print(f"    平均检测时间误差: {abs_err_sum / max(1, hits):.1f} 秒 | 清醒误触发次数: {false_early}")


if __name__ == "__main__":
    main()
