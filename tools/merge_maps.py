#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 maps/<owner>/<id>/ 的 210 张独立地图合并成 data/ 格式（新数据）。

输入（每张图）：nodes.csv, edges.csv, poi.csv, areas.csv, footprints.csv, meta.json
输出：scenes.csv, nodes.csv, edges.csv, poi.csv, areas.csv, footprints.csv
      + world_origins.csv（210 个入口经纬度，供运行时派生一张大地图）
      + 沿用旧的 users.csv / diaries.csv（场景 id 不变，1..210）
      + 旧 congestion.csv 先占位，合并后运行 tools/build_congestion.py 重算

规则：
- 场景 id 使用 1..210；owner 按 maps/bi|wang|shi 的 ID 段校验。
- 节点/POI 本地 id 统一映射为全局递增 id；startNode、edge.from/to、poi.nodeId、footprints.poiId 同步改写。
- 各图 area 的 sceneId 改写为全局 id。
- 孤立 footprint（poiId 不在本图 poi.csv 中）丢弃并统计（check_scenes 本来也不把这些算建筑）。
- view 由 meta 的经纬度 bbox 按该图 bbox 中心投影（与 fetch_osm.project 一致）。

用法：
  python tools/merge_maps.py --out data_new
  python tools/check_scenes.py --dir data_new
  python tools/merge_maps.py --apply        # 备份旧 data 并替换为 data_new
  python tools/build_congestion.py
  python tools/check_scenes.py
"""
import argparse
import csv
import json
import math
import os
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAPS = ROOT / "maps"
OWNER_RANGES = {"bi": (1, 70), "wang": (141, 210), "shi": (71, 140)}
REQUIRED = ["nodes.csv", "edges.csv", "poi.csv", "areas.csv", "footprints.csv", "meta.json"]


def project(lat, lon, lat0, lon0):
    x = (lon - lon0) * math.cos(math.radians(lat0)) * 111320.0
    y = -(lat - lat0) * 110540.0
    return round(x, 1), round(y, 1)


def read_rows(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        rd = csv.reader(f)
        header = next(rd)
        return header, [r for r in rd if r]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps", default=str(MAPS))
    ap.add_argument("--out", default=str(ROOT / "data_new"))
    ap.add_argument("--old-data", default=str(ROOT / "data"))
    ap.add_argument("--apply", action="store_true", help="把 data_new 替换进 data/（先备份旧 data）")
    args = ap.parse_args()
    maps_dir = Path(args.maps)
    out_dir = Path(args.out)
    old_dir = Path(args.old_data)

    metas = {}
    for owner, (lo, hi) in OWNER_RANGES.items():
        for p in sorted((maps_dir / owner).glob("*/meta.json")):
            d = p.parent
            m = json.loads(p.read_text(encoding="utf-8"))
            sid = int(m["id"])
            if not (lo <= sid <= hi):
                raise SystemExit(f"id {sid} 不属于 owner {owner} 的区间 {lo}-{hi}")
            if sid in metas:
                raise SystemExit(f"重复 scene id {sid}")
            missing = [f for f in REQUIRED if not (d / f).exists()]
            if missing:
                raise SystemExit(f"{d} 缺文件 {missing}")
            m["_dir"] = d
            metas[sid] = m
    if len(metas) != 210 or sorted(metas) != list(range(1, 211)):
        raise SystemExit(f"场景不齐：{len(metas)}，缺 {sorted(set(range(1, 211)) - set(metas))[:20]}")
    names = [metas[i]["name"] for i in range(1, 211)]
    if len(set(names)) != 210:
        from collections import Counter
        dup = [n for n, c in Counter(names).items() if c > 1]
        raise SystemExit(f"场景名重复：{dup}")
    out_dir.mkdir(parents=True, exist_ok=True)

    # 输出 writer
    f_sc = open(out_dir / "scenes.csv", "w", encoding="utf-8", newline="")
    f_n = open(out_dir / "nodes.csv", "w", encoding="utf-8", newline="")
    f_e = open(out_dir / "edges.csv", "w", encoding="utf-8", newline="")
    f_p = open(out_dir / "poi.csv", "w", encoding="utf-8", newline="")
    f_a = open(out_dir / "areas.csv", "w", encoding="utf-8", newline="")
    f_f = open(out_dir / "footprints.csv", "w", encoding="utf-8", newline="")
    w_sc = csv.writer(f_sc)
    w_n = csv.writer(f_n); w_e = csv.writer(f_e); w_p = csv.writer(f_p)
    w_a = csv.writer(f_a); w_f = csv.writer(f_f)
    w_sc.writerow(["id", "name", "type", "startNode", "heat", "rating",
                   "viewMinX", "viewMinY", "viewMaxX", "viewMaxY"])
    w_n.writerow(["id", "sceneId", "x", "y", "kind"])
    w_e.writerow(["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"])
    w_p.writerow(["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags",
                  "nodeId", "w", "h"])
    w_a.writerow(["sceneId", "kind", "x1", "y1", "x2", "y2", "..."])
    w_f.writerow(["poiId", "x1", "y1", "x2", "y2", "..."])

    node_total = poi_total = edge_total = 0
    dropped_fp = 0
    dropped_maps = []
    for sid in range(1, 211):
        m = metas[sid]
        d = m["_dir"]
        nh, nr = read_rows(d / "nodes.csv")
        eh, er = read_rows(d / "edges.csv")
        ph, pr = read_rows(d / "poi.csv")
        ah, ar = read_rows(d / "areas.csv")
        fh, fr = read_rows(d / "footprints.csv")
        if nh != ["id", "sceneId", "x", "y", "kind"]:
            raise SystemExit(f"{d}/nodes.csv 表头异常 {nh}")
        if eh != ["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"]:
            raise SystemExit(f"{d}/edges.csv 表头异常 {eh}")
        if ph != ["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags", "nodeId", "w", "h"]:
            raise SystemExit(f"{d}/poi.csv 表头异常 {ph}")

        # nodes: local id -> global id
        nmap = {}
        for r in nr:
            if len(r) < 5 or int(r[1]) != sid:
                raise SystemExit(f"{d}/nodes.csv 行异常 {r[:3]}")
            local = int(r[0])
            if local in nmap:
                raise SystemExit(f"{d} node id 重复 {local}")
            node_total += 1
            nmap[local] = node_total
            w_n.writerow([node_total, sid, r[2], r[3], r[4]])
        if len(nmap) < 1:
            raise SystemExit(f"{d} 没有节点")

        # POIs: local id -> global id
        pmap = {}
        for r in pr:
            if len(r) < 12 or int(r[1]) != sid:
                raise SystemExit(f"{d}/poi.csv 行异常 {r[:3]}")
            local = int(r[0])
            if local in pmap:
                raise SystemExit(f"{d} poi id 重复 {local}")
            nid = int(r[9])
            if nid not in nmap:
                raise SystemExit(f"{d} poi {local} 引用了不存在的 node {nid}")
            poi_total += 1
            pmap[local] = poi_total
            w_p.writerow([poi_total, sid, r[2], r[3], r[4], r[5], r[6], r[7], r[8],
                          nmap[nid], r[10], r[11]])

        # edges
        for r in er:
            if len(r) < 8 or int(r[0]) != sid:
                raise SystemExit(f"{d}/edges.csv 行异常 {r[:3]}")
            a, b = int(r[1]), int(r[2])
            if a not in nmap or b not in nmap:
                raise SystemExit(f"{d} edge 引用不存在 node {a}->{b}")
            edge_total += 1
            w_e.writerow([sid, nmap[a], nmap[b]] + r[3:8])

        # footprints: 只保留有对应 POI 的；孤立 footprint 丢弃
        for r in fr:
            if not r:
                continue
            local = int(r[0])
            if local not in pmap:
                dropped_fp += 1
                dropped_maps.append(f"{m['owner']}/{sid:03d}")
                continue
            w_f.writerow([pmap[local]] + r[1:])

        # areas
        for r in ar:
            if not r:
                continue
            if int(r[0]) != sid:
                raise SystemExit(f"{d}/areas.csv sceneId 异常 {r[:2]}")
            w_a.writerow([sid] + r[1:])

        # scenes + view projection
        start_local = int(m["startNode"])
        if start_local not in nmap:
            raise SystemExit(f"{d} startNode {start_local} 不在 nodes")
        s, w, n, e = [float(x) for x in m["bbox"]]
        lat0, lon0 = (s + n) / 2, (w + e) / 2
        v = m.get("view") or m["bbox"]
        vx1, vy1 = project(float(v[0]), float(v[1]), lat0, lon0)
        vx2, vy2 = project(float(v[2]), float(v[3]), lat0, lon0)
        w_sc.writerow([sid, m["name"], m["type"], nmap[start_local], int(float(m["heat"])),
                       float(m["rating"]), min(vx1, vx2), min(vy1, vy2), max(vx1, vx2), max(vy1, vy2)])

    for f in (f_sc, f_n, f_e, f_p, f_a, f_f):
        f.close()

    # 一张大地图：只输出 210 个入口经纬度，运行时由 AppService::buildWorldScene 投影 + Kruskal 连通。
    with open(out_dir / "world_origins.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "lat", "lon"])
        for sid in range(1, 211):
            lat, lon = metas[sid]["start"][:2]
            w.writerow([sid, lat, lon])

    # users / diaries 原样保留；congestion 旧文件先拷一份占位（可被 build_congestion 重写）
    for name in ("users.csv", "diaries.csv", "congestion.csv"):
        src = old_dir / name
        if src.exists():
            shutil.copy2(src, out_dir / name)
    # 日记媒体目录原样保留（check_scenes 会按 base/media/... 检查）
    media_src = old_dir / "media"
    if media_src.is_dir():
        shutil.copytree(media_src, out_dir / "media", dirs_exist_ok=True)

    # 写入合并摘要
    summary = {
        "scenes": 210, "nodes": node_total, "edges": edge_total, "pois": poi_total,
        "droppedOrphanFootprints": dropped_fp,
        "droppedOrphanMaps": sorted(set(dropped_maps)),
    }
    (out_dir / "merge_summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"merged: scenes=210 nodes={node_total} edges={edge_total} pois={poi_total} dropped_orphan_footprints={dropped_fp}")

    if args.apply:
        backup = ROOT.parent / "map_cache" / "data_before_independent"
        if old_dir.exists() and not backup.exists():
            shutil.copytree(old_dir, backup)
            print(f"backup old data -> {backup}")
        # 替换 data/ 中的 6 个地图 CSV + users/diaries（保留旧目录中其它文件）
        for name in ("scenes.csv", "nodes.csv", "edges.csv", "poi.csv", "areas.csv",
                     "footprints.csv", "users.csv", "diaries.csv", "congestion.csv",
                     "world_origins.csv"):
            if (out_dir / name).exists():
                shutil.copy2(out_dir / name, old_dir / name)
        print(f"applied {out_dir} -> {old_dir}; 请运行 tools/build_congestion.py 重算时变拥挤度")
    return 0


if __name__ == "__main__":
    sys.exit(main())
