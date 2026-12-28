<div align="center">

# 🪨 坠梦卵石 · NapDrop

**开源「爱迪生入睡检测 + 0 dB 无声掌心唤醒」办公桌午休智能鹅卵石**

*Open-Source Edison-Inspired Stage-N1 Sleep-Onset Detector & Silent Haptic Palm Alarm Pebble*

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)
[![MCU](https://img.shields.io/badge/MCU-WCH%20CH32V208%20%7C%20CH32L103%20%7C%20CH32V203-0ea5e9.svg)](#硬件演进-v1--v4)
[![PCB](https://img.shields.io/badge/PCB-4--Layer%20HDI%20%7C%200%20DRC-22c55e.svg)](#硬件演进-v1--v4)
[![3D Print](https://img.shields.io/badge/Enclosure-OpenSCAD%20%2B%20STL-f59e0b.svg)](#3d-打印外壳)

<img src="./assets/NapDrop_inspiration.jpg" alt="爱迪生钢球 vs 坠梦卵石 NapDrop" width="88%" />

</div>

---

## ✨ 项目简介

**NapDrop（坠梦卵石）** 是一颗平时摆在工位当 **温润解压鹅卵石 + 静音番茄钟** 的掌心硬件；午休趴桌或靠椅小睡时轻握在手心，它通过融合 **三路正交生理信号（8–12 Hz 生理微颤静默 + 双面隔空电容握持松弛 + 重力倾角微滚）** 精准锁定你**真正进入浅睡（Stage N1）的那一秒**，再通过 **0832 线性谐振马达（LRA）以 `< 22 dB` 绝对静音的掌心渐强脉冲** 温柔叫醒你：

- **不吵醒办公室**：告别手机闹钟响铃社死与桌面震动轰鸣，30 cm 外几乎听不见声音。
- **精准卡点不落深睡**：无论是 2 分钟秒睡还是翻来覆去 14 分钟才睡着，均从**真正入睡瞬间**起算 **15 分钟（NASA 黄金浅睡法则）**，避开 Stage N3 深睡惰性与起床气。
- **爱迪生 N1 灵感小睡**：复刻 2021 *Science Advances* 巴黎脑研究所实证的爱迪生“手握钢球打盹”范式，在 N1 浅睡停留 **45 秒**即刻唤醒，捕获灵感窗口。
- **零穿戴、低成本、全开源**：无需戴手表/耳机，完整公开 **V1 → V4 四代硬件方案（立创 EDA + KiCad）**、**算法仿真**、**嵌入式 C 核心源码**与 **3D 打印外壳（OpenSCAD + STL）**。

<div align="center">
  <img src="./assets/NapDrop_concept.jpg" alt="NapDrop 桌面产品概念图" width="82%" />
</div>

---

## 🧠 核心原理：三模态锁定 Stage N1 入睡临界点

只靠“掉地上摔落检测”在办公桌趴睡场景根本不可靠——手掌放松时卵石往往仍静静躺在半张开的手心里。NapDrop 在超低功耗架构下融合三路正交信号，采用 **三中二投票 + 15 s 静默防回握确认**：

1. **8–12 Hz 生理性肌颤静默（`LIS2DW12TR` / `LIS2DH12TR`）**：清醒握持时前臂屈肌持续放电会产生 `5–10 mg RMS` 微颤；滑入 Stage N1 肌张力抑制后，50 Hz 采样的 `4–15 Hz` 带通 RMS 跌入底噪（`< 1.8 mg`）。
2. **双面铜箔隔空电容握持松弛（MCU 原生硬件 `TouchKey`）**：顶/底外壳内壁贴覆纯铜箔电极，透过哑光外壳隔空检测手指与掌心耦合电容；手指哪怕仅自然微张 `1–3 mm`，电容即骤降 `25%–65%`。
3. **失张力重力倾角微滚**：手腕肌张力释放产生 `> 7.5°` 单调倾角漂移，并持续静止 `≥ 15 s` 不再回握，**100% 拒识清醒时手滑掉球又捡起的误触发**。

### 仿真与自测验证（[`simulation/sleep_onset_sim.py`](./simulation/sleep_onset_sim.py) & [`firmware/napdrop_core.c`](./firmware/napdrop_core.c)）
- **500 次蒙特卡洛随机测试**（入睡耗时 2–18 分钟随机分布，25% 叠加清醒手滑干扰）：±30 秒内命中率 **100.00%（500/500）**，平均时间误差 **1.2 秒**，清醒误触发 **0 次**。
- **硬件兜底保护**：内置 **35 分钟硬性安全上限**，即使全程失眠未睡着也绝不耽误下午工作。

---

## 🔧 硬件演进（V1 → V4）

本项目完整保留了从 **¥22 极客入门双层板** 演进至 **硬币大小 BLE 5.3 四层超紧凑版** 的四代迭代设计，全部通过嘉立创 EDA 专业版官方 DRC `0` 报错验收：

| 版本 | 主控 MCU | 传感器 / LRA 驱动 | PCB 规格与尺寸 | 结构与亮点 | 详细文档 |
| :---: | :--- | :--- | :--- | :--- | :--- |
| **V1** | `CH32V203F6P6`<br>(TSSOP-20) | `LIS2DH12TR` + `TC118S` 互补 PWM 直驱 | 2 层椭圆<br>`48 × 34 mm` | 极客性价比版（BOM **¥22.50**），PCB 双面沉金铺铜电极，附 KiCad 工程包 | [V1 评审](./docs/V1_设计评审与约束分析.md) · [BOM](./docs/V1_BOM与成本清单.md) |
| **V2** | `CH32L103F8P6`<br>(TSSOP-20) | `LIS2DW12TR` (14-bit) + `DRV2603RUNT` | 2 层异形铣槽<br>`48 × 34 mm` | 量产重构版（BOM **¥28.85**）：沉仓电池镂空 + MEMS 三边 U 型防应力槽 + 顶底弹片盲握，待机 `~2.5 µA` | [V2 方案与 BOM](./docs/V2_量产重构方案与BOM.md) |
| **V3** | `CH32L103F8U6`<br>(QFN-20) | `LIS2DW12TR` + `DRV2603RUNT` | **4 层 HDI**<br>`19.4 × 15.0 mm` | 极小四层版（面积仅 `288.8 mm²`，比 1 元硬币小 41%），左侧电池+右侧主板并排架构 | [V3 说明与 BOM](./docs/V3_Board3_极小4层版说明与BOM.md) |
| **V4 (推荐)** | **`CH32V208WBU6`**<br>(QFN-68, **BLE 5.3**) | `LIS2DW12TR` + `DRV2603RUNT` + 2.4G 陶瓷天线 | **4 层 HDI**<br>`25.4 × 18.0 mm` | **蓝牙 5.3 旗舰版**：原生 16 路 TouchKey + BLE 5.3（兼容 `CH32V208WBU6-EVT-R0` 固件直通）+ 完整 3D 打印外壳 | [V4 说明与 BOM](./docs/V4_CH32V208蓝牙版说明与BOM.md) |

### V4 `CH32V208` BLE 5.3 四层主板实景

| 3D 渲染实景 | 2D 布线实景 | 四层分层预览 |
| :---: | :---: | :---: |
| <img src="./assets/hardware_previews/V4_CH32V208_pcb_3d.png" width="280" /> | <img src="./assets/hardware_previews/V4_CH32V208_pcb_2d.png" width="280" /> | <img src="./assets/hardware_previews/V4_CH32V208_layers.png" width="280" /> |

<details>
<summary>点击展开 V1 / V2 / V3 历史版本 PCB 3D 预览</summary>

| V1（48×34mm 双层椭圆） | V2（沉仓镂空 + MEMS 应力槽） | V3 Board3（19.4×15mm 极小四层） |
| :---: | :---: | :---: |
| <img src="./assets/hardware_previews/V1_pcb_3d.png" width="260" /> | <img src="./assets/hardware_previews/V2_pcb_3d.png" width="260" /> | <img src="./assets/hardware_previews/V3_Board3_pcb_3d.png" width="260" /> |

</details>

---

## 🐚 3D 打印外壳

[`enclosure/`](./enclosure) 目录提供适配 **V4 `board_ch32` + 侧置软包锂电 + 上下泡棉铜箔电极** 的两套可直接 3D 打印（嘉立创 9600 哑光树脂 / PA12 尼龙）的外壳文件与工程蓝图：

| 概念图同款 · 非对称有机鹅卵石外壳（V2） | 功能验证版 · 工程蓝图（含 OpenSCAD 源码） |
| :---: | :---: |
| <img src="./enclosure/V4_Organic_Pebble_V2/NapDrop_Pebble_Preview.png" width="420" /> | <img src="./enclosure/V4_Functional_Shell/NapDrop_V4_Blueprint.png" width="420" /> |

- **有机鹅卵石版（[`enclosure/V4_Organic_Pebble_V2/`](./enclosure/V4_Organic_Pebble_V2)）**：上壳（带指腹微凹窝）、下壳、360° 半透明导光环、隐藏底键帽 4 件套 STL。
- **参数化功能版（[`enclosure/V4_Functional_Shell/`](./enclosure/V4_Functional_Shell)）**：完整 [`NapDrop_V4_Enclosure.scad`](./enclosure/V4_Functional_Shell/NapDrop_V4_Enclosure.scad) 参数化 OpenSCAD 源码与对应 STL，可按手头电池尺寸秒级微调。

---

## 📁 仓库目录结构

```text
NapDrop/
├── README.md                                  # 项目总览与快速上手
├── LICENSE                                    # MIT 开源协议
├── assets/
│   ├── NapDrop_inspiration.jpg                # 爱迪生钢球 vs 坠梦卵石灵感对比图
│   ├── NapDrop_concept.jpg                    # 桌面成品概念图
│   ├── NapDrop_exploded_view.html             # 交互式五层内部爆炸结构剖视图（浏览器打开）
│   └── hardware_previews/                     # V1 ~ V4 原理图、PCB 2D/3D 与分层走线预览图
├── docs/
│   ├── V1_BOM与成本清单.md
│   ├── V1_设计评审与约束分析.md
│   ├── V2_量产重构方案与BOM.md
│   ├── V3_Board3_极小4层版说明与BOM.md
│   ├── V4_CH32V208蓝牙版说明与BOM.md
│   └── NapDrop_嘉立创开源文档.docx
├── hardware/
│   ├── LCEDA_Pro/
│   │   ├── NapDrop_V1_LCEDA.zip               # 立创 EDA 专业版 V1 工程包
│   │   └── NapDrop_V2_V3_V4_LCEDA.zip         # 立创 EDA 专业版 V2/V3/V4 工程包（含 board_ch32）
│   └── KiCad_V1/                              # V1 KiCad 工程、LCSC BOM CSV 及参数化生成脚本
├── enclosure/
│   ├── V4_Functional_Shell/                   # V4 参数化 OpenSCAD 源码 + 蓝图 + STL
│   └── V4_Organic_Pebble_V2/                  # 概念图同款非对称有机鹅卵石 4 件套 STL
├── firmware/
│   └── napdrop_core.c                         # 50Hz 微颤滤波 + 三模态 N1 状态机 + LRA 渐强包络核心代码
└── simulation/
    └── sleep_onset_sim.py                     # 5 大午休场景 + 500 次蒙特卡洛入睡检测仿真
```

---

## 🚀 快速上手

### 1. 运行 Python 入睡检测仿真
```bash
python3 simulation/sleep_onset_sim.py
```

### 2. 编译并运行 C 嵌入式核心算法自测
```bash
cc -O2 -Wall -Wextra -Werror -DHOST_UNIT_TEST firmware/napdrop_core.c -lm -o /tmp/napdrop_test && /tmp/napdrop_test
```

### 3. 打开硬件工程打板
- **立创 EDA 专业版（推荐 V4 蓝牙版）**：下载 [`hardware/LCEDA_Pro/NapDrop_V2_V3_V4_LCEDA.zip`](./hardware/LCEDA_Pro/NapDrop_V2_V3_V4_LCEDA.zip)，在嘉立创 EDA 专业版中通过「文件 → 打开/导入」即可查看完整的 `Board1_2`（V2）、`Board3`（V3）与 `board_ch32`（V4）原理图及 PCB。
- **KiCad（V1 椭圆版）**：直接打开 [`hardware/KiCad_V1/NapDrop.kicad_pro`](./hardware/KiCad_V1/NapDrop.kicad_pro)，参考 [`立创EDA导入与核对指南.md`](./hardware/KiCad_V1/立创EDA导入与核对指南.md)。

### 4. 查看交互式爆炸剖视图
直接用浏览器打开 [`assets/NapDrop_exploded_view.html`](./assets/NapDrop_exploded_view.html)，支持拖动滑块拆装与外壳透视。

---

## 📄 开源协议

本项目基于 [MIT License](./LICENSE) 开源，欢迎自由复刻、魔改与二次创作！如果觉得有意思，欢迎点一颗 ⭐ Star。
