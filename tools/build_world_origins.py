#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""从 maps/<owner>/<id>/meta.json 提取每个场景的入口经纬度，供 C++ 派生大地图。

只需要 210 行入口点；不复制各场景内部节点。输出 data/world_origins.csv。
运行时 AppService::buildWorldScene() 统一投影，再用自写 Kruskal 连通成一张示意图。
"""
import csv
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parent.parent
out = ROOT / "data" / "world_origins.csv"

rows = {}
for owner in ("bi", "shi", "wang"):
    for meta in (ROOT / "maps" / owner).glob("*/meta.json"):
        m = json.loads(meta.read_text(encoding="utf-8"))
        rows[int(m["id"])] = m

missing = sorted(set(range(1, 211)) - set(rows))
if missing:
    raise SystemExit(f"缺少 meta：{missing[:20]}")

with out.open("w", encoding="utf-8", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id", "lat", "lon"])
    for sid in range(1, 211):
        lat, lon = rows[sid]["start"][:2]
        w.writerow([sid, lat, lon])
print(f"wrote {out} ({len(rows)} entrances)")
