# -*- coding: utf-8 -*-
"""生成 data/congestion.csv（F6 时变拥挤度，96 个 15 分钟片）。

字段：sceneId,roadType,slice,factor
- roadType：0 步道 / 1 主路 / 2 窄巷·台阶
- slice：0..95（0 表示 00:00–00:15，96 表示 24:00）
- factor：通行效率系数 (0,1]；实际速度 = v0 * baseCong * factor * 方式倍率。
  早/晚高峰 factor 降低（更拥挤），夜间接近 1.0。

曲线：
- 校园：早高峰 08:00、午间 12:30、晚高峰 18:15 附近；
- 景区：白天 10:00–16:00 游客高峰；
- 每个场景随机相位偏移 ±1.5 小时并加 ±0.02 噪声，固定种子（7000 + sceneId）可复现；
- 主路（roadType=1）高峰降速最明显，步道次之，台阶/窄巷最小。
不逐边存 96 个数，避免内存/文件膨胀。

用法：
  python tools/build_congestion.py
"""
import csv
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data")
SLICES = 96
SLICE_MINUTES = 15
ROAD_TYPES = 3

# 各道路类型在高峰时的“受影响程度”
ROAD_AMP = {0: 0.80, 1: 1.15, 2: 0.65}
# 场景类型的最大降速幅度（主路 × ROAD_AMP[1] 后约 0.59 / 0.54）
DEPTH = {"校园": 0.36, "景区": 0.40}


def bump(t, center, half_width):
    """以 center 为中心的圆顶峰；t 与 center 单位为时间片，按 96 环绕。"""
    d = abs(t - center)
    d = min(d, SLICES - d)
    if d >= half_width:
        return 0.0
    return 0.5 * (1.0 + math.cos(math.pi * d / half_width))


def peak_of(scene_type, t):
    if scene_type == "校园":
        return max(bump(t, 33, 6),       # 08:15 早高峰
                   0.80 * bump(t, 50, 5),  # 12:30 午间
                   bump(t, 73, 7))       # 18:15 晚高峰
    # 景区：白天游客高峰
    return max(bump(t, 46, 10), 0.92 * bump(t, 58, 11))


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def main():
    scenes_path = os.path.join(DATA, "scenes.csv")
    if not os.path.exists(scenes_path):
        raise SystemExit("缺少 data/scenes.csv，先运行 tools/build_scenes.py")
    with open(scenes_path, newline="", encoding="utf-8-sig") as f:
        scenes = [(int(r[0]), r[1], r[2]) for r in list(csv.reader(f))[1:] if r]

    out_path = os.path.join(DATA, "congestion.csv")
    rows = 0
    fmin, fmax = 9.0, 0.0
    with open(out_path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["sceneId", "roadType", "slice", "factor"])
        for sid, name, scene_type in scenes:
            rnd = random.Random(7000 + sid)
            phase = rnd.randint(-6, 6)          # ±1.5 小时相位偏移
            amp_scale = rnd.uniform(0.92, 1.08)
            depth = DEPTH.get(scene_type, 0.36) * amp_scale
            for road_type in range(ROAD_TYPES):
                amp = ROAD_AMP[road_type]
                for sl in range(SLICES):
                    t = (sl - phase) % SLICES
                    peak = peak_of(scene_type, t)
                    factor = 1.0 - depth * amp * peak + rnd.uniform(-0.02, 0.02)
                    factor = round(clamp(factor, 0.32, 1.0), 3)
                    fmin = min(fmin, factor)
                    fmax = max(fmax, factor)
                    w.writerow([sid, road_type, sl, "%.3f" % factor])
                    rows += 1
    print("写入 %s：%d 个场景 × %d 道路类型 × %d 时间片 = %d 行"
          % (out_path, len(scenes), ROAD_TYPES, SLICES, rows))
    print("factor 范围 %.3f ~ %.3f（越小越拥挤）" % (fmin, fmax))


if __name__ == "__main__":
    main()
