#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""构建离线「北京大地图」数据（高德仅构建时使用；运行时完全离线）。

用法（密钥只放本机环境变量，禁止写入仓库/日志）：
  $env:AMAP_WEB_SERVICE_KEY = "..."   # 高德 Web 服务 key
  python tools/build_world.py

输出（提交到 data/，运行时只读本地文件，不联网）：
  data/world_scenes.csv   id,name,type,owner,lat,lon,dist_km,far
  data/world_edges.csv    from,to,distance_m,duration_s,mode,source,points
  data/world_bg.png       高德静态底图（构建时下载，离线显示）
  data/world_meta.json    中心/缩放/数量/远郊点/路线统计

说明：
- 场景锚点：210 张图 meta.bbox 中心（WGS84）→ 高德 GCJ-02；43 中央美术学院用高德
  地址查询修正（原地图 bbox 定位错了，见 D36/D40）。
- 远郊阈值：距天安门直线 > 80 km 的场景（5 张：101 雾灵山、18 司马台、32 松山、
  167 金海湖、168 石林峡）只在大地图上展示，不接入跨场景路线图。
- 其余 205 个场景构成场景级图：每个点连最近的 k 个场景 + 连通分量桥接。
- 每条边在构建时向高德请求一条真实路线（近的优先步行，远的优先驾车，失败互相回退），
  保存精简后的折线、距离、耗时；全部失败时退化为直线估算并标记 estimate。
- 原始 API 缓存放仓库外 `map_cache/world/`，支持断点续跑；不包含 key。
"""
import argparse
import csv
import json
import math
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"
CACHE = ROOT.parent / "map_cache" / "world"
CENTER = (39.98, 116.45)       # GCJ-02，静态底图中心
ZOOM = 9
IMG_LOGICAL = 1024
IMG_SCALE = 2
FAR_KM = 80.0
CENTER_CITY = (39.9087, 116.3975)  # 天安门附近（近似 GCJ），只用于挑远郊点
API = "https://restapi.amap.com"


def hav(a, b):
    R = 6371.0
    la1, lo1 = map(math.radians, a)
    la2, lo2 = map(math.radians, b)
    d = math.sin((la2 - la1) / 2) ** 2 + math.cos(la1) * math.cos(la2) * math.sin((lo2 - lo1) / 2) ** 2
    return 2 * R * math.asin(math.sqrt(d))


def curl_json(url, params, timeout=35, out=None):
    args = ["curl.exe", "-sS", "--ssl-no-revoke", "--max-time", str(timeout), "-G"]
    for k, v in params.items():
        args += ["--data-urlencode", f"{k}={v}"]
    if out:
        args += ["-o", out]
    args += [url]
    r = subprocess.run(args, capture_output=True)
    if out:
        return r.returncode
    try:
        return json.loads(r.stdout.decode("utf-8"))
    except Exception:  # noqa: BLE001
        return {"status": "0", "info": "bad-json", "raw": r.stdout[:120].decode("utf-8", "replace")}


def _tf_lat(x, y):
    a = 6378245.0
    ee = 0.00669342162296594323
    r = -100.0 + 2.0 * x + 3.0 * y + 0.2 * y * y + 0.1 * x * y + 0.2 * math.sqrt(abs(x))
    r += (20.0 * math.sin(6.0 * x * math.pi) + 20.0 * math.sin(2.0 * x * math.pi)) * 2.0 / 3.0
    r += (20.0 * math.sin(y * math.pi) + 40.0 * math.sin(y / 3.0 * math.pi)) * 2.0 / 3.0
    r += (160.0 * math.sin(y / 12.0 * math.pi) + 320.0 * math.sin(y * math.pi / 30.0)) * 2.0 / 3.0
    return r


def _tf_lon(x, y):
    a = 6378245.0
    ee = 0.00669342162296594323
    r = 300.0 + x + 2.0 * y + 0.1 * x * x + 0.1 * x * y + 0.1 * math.sqrt(abs(x))
    r += (20.0 * math.sin(6.0 * x * math.pi) + 20.0 * math.sin(2.0 * x * math.pi)) * 2.0 / 3.0
    r += (20.0 * math.sin(x * math.pi) + 40.0 * math.sin(x / 3.0 * math.pi)) * 2.0 / 3.0
    r += (150.0 * math.sin(x / 12.0 * math.pi) + 300.0 * math.sin(x / 30.0 * math.pi)) * 2.0 / 3.0
    return r


def wgs2gcj(lat, lon):
    """本地 WGS84 -> GCJ-02（AMap 坐标转换配额不足时用；误差约数米）。"""
    a = 6378245.0
    ee = 0.00669342162296594323
    dlat = _tf_lat(lon - 105.0, lat - 35.0)
    dlon = _tf_lon(lon - 105.0, lat - 35.0)
    radlat = math.radians(lat)
    magic = math.sin(radlat)
    magic = 1.0 - ee * magic * magic
    sqrtmagic = math.sqrt(magic)
    dlat = (dlat * 180.0) / ((a * (1.0 - ee)) / (magic * sqrtmagic) * math.pi)
    dlon = (dlon * 180.0) / (a / sqrtmagic * math.cos(radlat) * math.pi)
    return lat + dlat, lon + dlon


def geocode(key, address):
    d = curl_json(API + "/v3/geocode/geo", {"key": key, "city": "北京", "address": address})
    if str(d.get("status")) != "1" or not d.get("geocodes"):
        return None
    loc = d["geocodes"][0].get("location", "")
    if "," not in loc:
        return None
    lo, la = loc.split(",")[:2]
    return (float(la), float(lo))


def project(lat, lon, z=ZOOM):
    """标准 Web Mercator 逻辑像素（与 AMap 静态图 zoom/center 对应）。"""
    n = 256.0 * (2 ** z)
    x = (lon + 180.0) / 360.0 * n
    r = math.radians(lat)
    y = (1.0 - math.log(math.tan(r) + 1.0 / math.cos(r)) / math.pi) / 2.0 * n
    return x, y


def simplify(points, tol=0.00018, max_points=120):
    if len(points) <= 2:
        return points
    # Douglas-Peucker（经纬度近似平面，tol 约 20m）
    def dp(lo, hi, keep):
        if hi - lo < 2:
            return
        ax, ay = points[lo][1], points[lo][0]
        bx, by = points[hi][1], points[hi][0]
        dx, dy = bx - ax, by - ay
        den = math.hypot(dx, dy)
        md = -1.0
        mi = -1
        for i in range(lo + 1, hi):
            px, py = points[i][1], points[i][0]
            d = abs(dx * (ay - py) - dy * (ax - px)) / den if den > 1e-12 else math.hypot(px - ax, py - ay)
            if d > md:
                md, mi = d, i
        if md > tol:
            keep.add(mi)
            dp(lo, mi, keep)
            dp(mi, hi, keep)
    keep = {0, len(points) - 1}
    dp(0, len(points) - 1, keep)
    out = [points[i] for i in sorted(keep)]
    if len(out) > max_points:
        step = (len(out) - 1) / float(max_points - 1)
        out = [out[round(i * step)] for i in range(max_points)]
    return out


def parse_polyline(path_obj):
    pts = []
    for st in path_obj.get("steps", []) or []:
        poly = st.get("polyline", "")
        if not poly:
            continue
        for seg in poly.split(";"):
            if "," not in seg:
                continue
            lo, la = seg.split(",")[:2]
            try:
                p = (float(la), float(lo))
            except ValueError:
                continue
            if not pts or abs(pts[-1][0] - p[0]) > 1e-8 or abs(pts[-1][1] - p[1]) > 1e-8:
                pts.append(p)
    return pts


def fetch_route(key, a, b):
    """返回 {mode,source,distance_m,duration_s,points}；失败返回 None。"""
    d_km = hav(a, b)
    order = ["walking", "driving"] if d_km <= 9.0 else ["driving", "walking"]
    for mode in order:
        params = {"key": key, "origin": f"{a[1]:.6f},{a[0]:.6f}",
                  "destination": f"{b[1]:.6f},{b[0]:.6f}", "show_fields": "cost,polyline"}
        r = curl_json(API + "/v5/direction/" + mode, params, timeout=30)
        if str(r.get("status")) != "1":
            continue
        paths = (r.get("route") or {}).get("paths") or []
        if not paths:
            continue
        p = paths[0]
        try:
            dist = float(p.get("distance") or 0)
        except ValueError:
            dist = 0.0
        cost = p.get("cost") or {}
        try:
            dur = float(cost.get("duration") or p.get("duration") or 0)
        except ValueError:
            dur = 0.0
        pts = parse_polyline(p)
        if len(pts) < 2:
            continue
        pts = simplify(pts)
        if dist <= 0:
            dist = d_km * 1000.0
        if dur <= 0:
            dur = dist / (1.25 if mode == "walking" else 8.0)
        return {"mode": mode, "source": "amap_" + mode, "distance_m": round(dist, 1),
                "duration_s": round(dur, 1), "points": pts}
    # 直线估算兜底
    if d_km <= 9.0:
        dist = d_km * 1000.0 * 1.25
        speed = 1.25 / 1.25
    else:
        dist = d_km * 1000.0 * 1.25
        speed = 8.0
    return {"mode": "estimate", "source": "straight_estimate", "distance_m": round(dist, 1),
            "duration_s": round(dist / speed, 1), "points": simplify([a, b])}


def connected_components(nodes, edges):
    adj = {i: set() for i in nodes}
    for a, b in edges:
        adj[a].add(b); adj[b].add(a)
    seen = set(); comps = []
    for i in nodes:
        if i in seen:
            continue
        comp = set([i]); st = [i]; seen.add(i)
        while st:
            u = st.pop()
            for v in adj[u]:
                if v not in seen:
                    seen.add(v); comp.add(v); st.append(v)
        comps.append(comp)
    return comps


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--key", default="", help="高德 Web 服务 key；也可用 AMAP_WEB_SERVICE_KEY")
    ap.add_argument("--k", type=int, default=4, help="每个核心场景连接最近 k 个（默认 4）")
    ap.add_argument("--skip-routes", action="store_true", help="只构建场景/图；不请求路线（调试用）")
    args = ap.parse_args()
    key = (args.key or os.environ.get("AMAP_WEB_SERVICE_KEY", "")).strip()
    if not key:
        raise SystemExit("缺少 AMAP_WEB_SERVICE_KEY（仅构建时使用，不要写入仓库）")
    CACHE.mkdir(parents=True, exist_ok=True)

    # 读 210 张图的 meta
    import glob
    metas = {}
    for p in glob.glob(str(ROOT / "maps" / "*" / "*" / "meta.json")):
        m = json.load(open(p, encoding="utf-8"))
        metas[int(m["id"])] = m
    if len(metas) != 210:
        raise SystemExit(f"maps meta 数不是 210：{len(metas)}")
    ids = sorted(metas)
    wgs = []
    for sid in ids:
        b = metas[sid]["bbox"]
        wgs.append(((b[0] + b[2]) / 2.0, (b[1] + b[3]) / 2.0))
    print("WGS anchors:", len(wgs), flush=True)
    # 高德 coordinate/convert 配额有限（实测 120 个后 CUQPS_HAS_EXCEEDED_THE_LIMIT），
    # 改用本地 WGS84->GCJ-02 公式；高德只用于 geocode（43）、路线、静态图。
    gps = [wgs2gcj(la, lo) for la, lo in wgs]
    print("local WGS->GCJ done", flush=True)

    # 修正 43 中央美术学院（原 bbox 落点 553km 外）；其余用 bbox 中心。
    ca = geocode(key, "中央美术学院")
    print("geocode 43:", ca, flush=True)
    if ca is None:
        # 高德 geocode 配额不足时的构建期回退（12/28 已由高德地址查询核实）
        ca = (39.983546, 116.463893)
        print("geocode 43 fallback to verified AMap coordinate", flush=True)
    if hav(ca, CENTER_CITY) > 60:
        raise SystemExit("43 中央美术学院高德定位仍异常；请检查 key/地址")
    fixed = {}
    for idx, sid in enumerate(ids):
        la, lo = gps[idx]
        if sid == 43:
            la, lo = ca
            fixed[sid] = {"old": gps[idx], "new": ca}
        fixed[sid] = fixed.get(sid, {"new": [la, lo]})
        fixed[sid].update({"lat": la, "lon": lo})
    # 距离（GCJ 与 WGS 在 ~10km 尺度差可忽略；用 GCJ 一致）
    rows = []
    for sid in ids:
        m = metas[sid]; la, lo = fixed[sid]["lat"], fixed[sid]["lon"]
        dist = hav(CENTER_CITY, (la, lo))
        far = dist > FAR_KM
        rows.append({"id": sid, "name": m["name"], "type": m["type"], "owner": m["owner"],
                     "lat": round(la, 6), "lon": round(lo, 6), "dist_km": round(dist, 1),
                     "far": 1 if far else 0})
    core = [r["id"] for r in rows if not r["far"]]
    far_ids = [r["id"] for r in rows if r["far"]]
    print(f"core={len(core)} far={len(far_ids)} {far_ids}", flush=True)

    # kNN 图 + 连通分量桥接
    def centroid(sid):
        r = next(x for x in rows if x["id"] == sid)
        return (r["lat"], r["lon"])
    edges = set()
    for i in core:
        a = centroid(i)
        near = sorted((hav(a, centroid(j)), j) for j in core if j != i)[:args.k]
        for d, j in near:
            if d < 0.05:  # 103 大运河森林公园 / 173 通州运河公园 同址，别生成 0 距离边
                continue
            edges.add((min(i, j), max(i, j)))
    comps = connected_components(core, edges)
    print("kNN edges:", len(edges), "components:", len(comps), flush=True)
    while len(comps) > 1:
        best = None
        for ci in range(len(comps)):
            for cj in range(ci + 1, len(comps)):
                for a in comps[ci]:
                    for b in comps[cj]:
                        d = hav(centroid(a), centroid(b))
                        if d < 0.05:
                            continue
                        if best is None or d < best[0]:
                            best = (d, a, b, ci, cj)
        _, a, b, ci, cj = best
        edges.add((min(a, b), max(a, b)))
        merged = comps[ci] | comps[cj]
        comps = [c for k, c in enumerate(comps) if k not in (ci, cj)] + [merged]
        print(f"  bridge {a}->{b} {best[0]:.1f}km, comps now {len(comps)}", flush=True)

    # 路线缓存（断点续跑）
    cache_path = CACHE / "edge_routes.json"
    cache = json.loads(cache_path.read_text(encoding="utf-8")) if cache_path.exists() else {}
    edge_rows = []
    ordered = sorted(edges)
    if not args.skip_routes:
        for n, (a, b) in enumerate(ordered):
            ek = f"{a}-{b}"
            if ek in cache:
                r = cache[ek]
            else:
                r = fetch_route(key, centroid(a), centroid(b))
                cache[ek] = r
                if n % 20 == 0:
                    cache_path.write_text(json.dumps(cache, ensure_ascii=False), encoding="utf-8")
                time.sleep(0.08)
            pts = ";".join(f"{lo:.6f},{la:.6f}" for la, lo in r["points"])
            edge_rows.append({"from": a, "to": b, "distance_m": r["distance_m"],
                              "duration_s": r["duration_s"], "mode": r["mode"],
                              "source": r["source"], "points": pts})
            if n % 25 == 0:
                print(f"  route {n}/{len(ordered)} {a}-{b} {r['mode']} {r['distance_m']/1000:.1f}km", flush=True)
        cache_path.write_text(json.dumps(cache, ensure_ascii=False), encoding="utf-8")
    else:
        for a, b in ordered:
            r = cache.get(f"{a}-{b}") or fetch_route(key, centroid(a), centroid(b))
            pts = ";".join(f"{lo:.6f},{la:.6f}" for la, lo in r["points"])
            edge_rows.append({"from": a, "to": b, "distance_m": r["distance_m"],
                              "duration_s": r["duration_s"], "mode": r["mode"],
                              "source": r["source"], "points": pts})

    # 静态底图
    bg_path = DATA / "world_bg.png"
    rc = curl_json(API + "/v3/staticmap",
                   {"key": key, "location": f"{CENTER[1]},{CENTER[0]}", "zoom": ZOOM,
                    "size": f"{IMG_LOGICAL}*{IMG_LOGICAL}", "scale": IMG_SCALE}, out=str(bg_path))
    if rc != 0 or not bg_path.exists() or bg_path.stat().st_size < 20000:
        raise SystemExit("静态底图下载失败")
    print("static map:", bg_path.stat().st_size, "bytes", flush=True)

    # 写 CSV
    with open(DATA / "world_scenes.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["id", "name", "type", "owner", "lat", "lon", "dist_km", "far"])
        w.writeheader(); w.writerows(rows)
    with open(DATA / "world_edges.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["from", "to", "distance_m", "duration_s", "mode", "source", "points"])
        w.writeheader(); w.writerows(edge_rows)
    mode_counts = {}
    for e in edge_rows:
        mode_counts[e["mode"]] = mode_counts.get(e["mode"], 0) + 1
    meta = {"builtAt": time.strftime("%Y-%m-%d %H:%M:%S"), "center": {"lat": CENTER[0], "lon": CENTER[1]},
            "zoom": ZOOM, "imagePx": IMG_LOGICAL * IMG_SCALE, "sceneCount": len(rows),
            "coreCount": len(core), "farIds": far_ids, "farKmThreshold": FAR_KM,
            "edgeCount": len(edge_rows), "edgeModes": mode_counts, "k": args.k,
            "fixed43": fixed.get(43), "note": "AMap only at build time; runtime offline; 远郊点只展示，不进路线图"}
    (DATA / "world_meta.json").write_text(json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("written: world_scenes.csv", len(rows), "world_edges.csv", len(edge_rows), dict(mode_counts), flush=True)


if __name__ == "__main__":
    main()
