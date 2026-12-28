#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""离线大地图数据体检：不联网，只读 data/world_*。

检查：210 场景锚点、5 个远郊点、43 修正、205 核心图连通、边/折线合法、
跨场景路线存在性（如 颐和园 1 → 北京大学 36、颐和园 1 → 龙庆峡 171）。
"""
import csv
import heapq
import json
import math
import sys
from collections import defaultdict, deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "data"


def hav(a, b):
    R = 6371.0
    la1, lo1 = map(math.radians, a); la2, lo2 = map(math.radians, b)
    d = math.sin((la2 - la1) / 2) ** 2 + math.cos(la1) * math.cos(la2) * math.sin((lo2 - lo1) / 2) ** 2
    return 2 * R * math.asin(math.sqrt(d))


def dijkstra(nodes, edges, src, dst, by):
    adj = defaultdict(list)
    for e in edges:
        adj[e["a"]].append((e["b"], e["distance_m"], e["duration_s"], e["mode"]))
        adj[e["b"]].append((e["a"], e["distance_m"], e["duration_s"], e["mode"]))
    dist = {src: 0.0}; dur = {src: 0.0}; par = {}; pq = [(0.0, src)]
    while pq:
        d, u = heapq.heappop(pq)
        if u == dst:
            break
        if d > dist.get(u, 1e18) + 1e-9:
            continue
        for v, w, t, m in adj[u]:
            nd = d + w
            if nd < dist.get(v, 1e18) - 1e-9:
                dist[v] = nd; dur[v] = dur[u] + t; par[v] = u
                heapq.heappush(pq, (nd, v))
    if dst not in dist:
        return None
    path = []; u = dst
    while True:
        path.append(u)
        if u == src:
            break
        u = par[u]
    path.reverse()
    return path, dist[dst], dur.get(dst, 0.0)


def main():
    sc = list(csv.DictReader(open(D / "world_scenes.csv", encoding="utf-8-sig")))
    ed = list(csv.DictReader(open(D / "world_edges.csv", encoding="utf-8-sig")))
    meta = json.loads((D / "world_meta.json").read_text(encoding="utf-8"))
    by = {int(r["id"]): r for r in sc}
    errs = []
    if len(sc) != 210 or sorted(by) != list(range(1, 211)): errs.append(f"场景数/ID 不等于 1..210：{len(sc)}")
    if len({r["name"] for r in sc}) != 210: errs.append("场景名不唯一")
    far = [int(r["id"]) for r in sc if r["far"] == "1"]
    if sorted(far) != [18, 32, 101, 167, 168]: errs.append(f"远郊集合异常：{far}")
    for r in sc:
        la, lo = float(r["lat"]), float(r["lon"])
        if not (39.0 < la < 41.3 and 115.0 < lo < 118.0): errs.append(f"{r['id']} 锚点越界 {la},{lo}")
    if hav((float(by[43]["lat"]), float(by[43]["lon"])), (39.9087, 116.3975)) > 40:
        errs.append("43 中央美术学院锚点仍不在北京")
    core = [int(r["id"]) for r in sc if r["far"] == "0"]
    if len(core) != 205: errs.append(f"核心场景不是 205：{len(core)}")
    seen = set(); edges = []
    adj = defaultdict(set)
    for i, r in enumerate(ed):
        a, b = int(r["from"]), int(r["to"])
        if a == b: errs.append(f"边自环 {a}")
        if a not in by or b not in by: errs.append(f"边端点不存在 {a}-{b}")
        if by[a]["far"] == "1" or by[b]["far"] == "1": errs.append(f"远郊点进了路线图 {a}-{b}")
        key = (min(a, b), max(a, b))
        if key in seen: errs.append(f"重复边 {key}")
        seen.add(key)
        pts = r["points"].split(";") if r["points"] else []
        if len(pts) < 2: errs.append(f"边 {key} 折线点 <2")
        for p in pts[:3] + pts[-3:]:
            lo, la = map(float, p.split(",")[:2])
            if not (39.0 < la < 41.3 and 115.0 < lo < 118.0): errs.append(f"边 {key} 折线越界"); break
        dm = float(r["distance_m"]); du = float(r["duration_s"])
        if dm <= 0 or du <= 0: errs.append(f"边 {key} 距离/耗时不正")
        if r["mode"] not in ("walking", "driving", "estimate"): errs.append(f"边 {key} mode={r['mode']}")
        edges.append({"a": a, "b": b, "distance_m": dm, "duration_s": du, "mode": r["mode"]})
        adj[a].add(b); adj[b].add(a)
    # 连通性
    q = deque([core[0]]); vis = {core[0]}
    while q:
        u = q.popleft()
        for v in adj[u]:
            if v not in vis: vis.add(v); q.append(v)
    if len(vis) != len(core): errs.append(f"核心图不连通 {len(vis)}/{len(core)}")
    ok_routes = []
    for a, b in [(1, 36), (1, 171), (36, 141), (1, 170), (100, 99)]:
        r = dijkstra(None, edges, a, b, by)
        if r is None:
            errs.append(f"路线不存在 {a}->{b}")
        else:
            ok_routes.append((a, b, len(r[0]), r[1] / 1000, r[2] / 60))
    if not (D / "world_bg.png").exists() or (D / "world_bg.png").stat().st_size < 20000:
        errs.append("world_bg.png 缺失/过小")
    # 路线合理性：1->171 不应绕出离谱长路
    r171 = next((x for x in ok_routes if x[0] == 1 and x[1] == 171), None)
    if r171 and r171[3] > 260:
        errs.append(f"1->171 路线绕行过长：{r171[3]:.1f}km（应 <260）")
    if r171 and r171[2] > 30:
        errs.append(f"1->171 节点过多：{r171[2]}")
    print(f"world_scenes={len(sc)} core={len(core)} far={sorted(far)} edges={len(edges)} modes={meta.get('edgeModes')}")
    for a, b, hops, km, mins in ok_routes:
        print(f"  route {a}->{b}: {hops} nodes, {km:.1f} km, {mins:.0f} min")
    if errs:
        print("WORLD CHECK FAIL")
        for e in errs[:20]: print("  -", e)
        return 1
    print("WORLD CHECK PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
