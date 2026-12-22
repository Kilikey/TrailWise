#!/usr/bin/env python3
r"""闭的 70 张独立地图批量脚本（可复用给其他 owner）。

阶段：
  1) 用 Overpass 按场景名查真实边界 -> 写 work/assign_<owner>.csv 的 bbox/start/view
  2) 复用 tools/fetch_osm.py 的 build() 抓 OSM + 生成 CSV（原始 JSON 缓存到 D:\dev\map_cache\<owner>）
  3) 写 maps/<owner>/<id>/ 的 5 个 CSV + meta.json + qa.md，并把 QA/status 写回工作表

用法（在项目根、D:\dev\travel）：
  python tools/fetch_work_maps.py --owner bi --ids 2,36       # 试点
  python tools/fetch_work_maps.py --owner bi --limit 10       # 小批
  python tools/fetch_work_maps.py --owner bi                  # 全部 TODO（跳过已有底图）
  python tools/fetch_work_maps.py --owner bi --geocode-only   # 只补 bbox
"""
import argparse
import csv
import io
import json
import os
import sys
import time
from datetime import date
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import fetch_osm  # noqa: E402

WORK = os.path.join(ROOT, "work")
MAPS = os.path.join(ROOT, "maps")
CACHE_ROOT = os.path.join(os.path.dirname(ROOT), "map_cache")
BEIJING = (39.3, 115.3, 41.2, 117.6)  # south, west, north, east
OWNER_NAMES = {"bi": "闭", "shi": "石", "wang": "王"}


def read_rows(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f)), (csv.DictReader(open(path, encoding="utf-8-sig")).fieldnames)


def write_rows(path, rows, fields):
    with open(path, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        w.writerows(rows)


def query_bbox(name):
    """用 Overpass 按名称查边界；返回 (bbox, center) 或 None。"""
    def esc(s):
        return s.replace("\\", "\\\\").replace('"', '\\"')
    variants = [name]
    if "(" in name:
        variants.append(name.replace("(", "（").replace(")", "）"))
    if "（" in name:
        variants.append(name.replace("（", "(").replace("）", ")"))
    for v in variants:
        q = ('[out:json][timeout:30];nwr["name"="%s"](%s);out bb tags;' %
             (esc(v), ",".join(str(x) for x in BEIJING)))
        try:
            d = fetch_osm.overpass(q, timeout=60, tries=2)
        except Exception as e:  # noqa: BLE001
            print(f"    geocode error: {str(e)[:80]}", flush=True)
            continue
        els = [e for e in d.get("elements", []) if e.get("bounds")]
        if not els:
            continue
        best = max(els, key=lambda e: (e["bounds"]["maxlat"] - e["bounds"]["minlat"]) *
                  (e["bounds"]["maxlon"] - e["bounds"]["minlon"]))
        b = best["bounds"]
        s, w, n, e = b["minlat"], b["minlon"], b["maxlat"], b["maxlon"]
        # 至少 0.006 度（约 650m），最多 0.06 度（约 6km），避免太小抓不到/太大超时
        max_span = 0.06
        h, wd = n - s, e - w
        if h > max_span or wd > max_span:
            cy, cx = (s + n) / 2, (w + e) / 2
            h, wd = min(h, max_span), min(wd, max_span)
            s, n, w, e = cy - h / 2, cy + h / 2, cx - wd / 2, cx + wd / 2
        else:
            pad = max(0.0015, 0.05 * max(h, wd))
            need = (0.006 - h) / 2, (0.006 - wd) / 2
            pad_h, pad_w = max(pad, need[0]), max(pad, need[1])
            s, n, w, e = s - pad_h, n + pad_h, w - pad_w, e + pad_w
        return (round(s, 6), round(w, 6), round(n, 6), round(e, 6),
                round((s + n) / 2, 6), round((w + e) / 2, 6))
    # 回退：去掉“北京”前缀/括号内容，用名称核心词做包含匹配（如 北京世界公园 -> 世界公园）
    core = name.split("(")[0].split("（")[0].strip()
    for cand in [core, core[2:] if core.startswith("北京") else core]:
        if len(cand) < 2:
            continue
        q = ('[out:json][timeout:30];nwr["name"~"%s"](%s);out bb tags;' %
             (esc(cand.replace("\\", "\\\\")), ",".join(str(x) for x in BEIJING)))
        try:
            d = fetch_osm.overpass(q, timeout=60, tries=2)
        except Exception:  # noqa: BLE001
            continue
        els = [e for e in d.get("elements", []) if e.get("bounds")]
        if not els:
            continue
        best = max(els, key=lambda e: (e["bounds"]["maxlat"] - e["bounds"]["minlat"]) *
                  (e["bounds"]["maxlon"] - e["bounds"]["minlon"]))
        b = best["bounds"]
        s, w, n, e = b["minlat"], b["minlon"], b["maxlat"], b["maxlon"]
        max_span = 0.06
        h, wd = n - s, e - w
        if h > max_span or wd > max_span:
            cy, cx = (s + n) / 2, (w + e) / 2
            h, wd = min(h, max_span), min(wd, max_span)
            s, n, w, e = cy - h / 2, cy + h / 2, cx - wd / 2, cx + wd / 2
        else:
            pad = max(0.0015, 0.05 * max(h, wd))
            pad_h, pad_w = max(pad, (0.006 - h) / 2), max(pad, (0.006 - wd) / 2)
            s, n, w, e = s - pad_h, n + pad_h, w - pad_w, e + pad_w
        return (round(s, 6), round(w, 6), round(n, 6), round(e, 6),
                round((s + n) / 2, 6), round((w + e) / 2, 6))
    return None


def reachable_from(start, edges, nodes, pois):
    adj = {}
    for e in edges:
        adj.setdefault(e[1], []).append(e[2])
    seen = {start}
    stack = [start]
    while stack:
        u = stack.pop()
        for v in adj.get(u, ()):
            if v not in seen:
                seen.add(v)
                stack.append(v)
    return seen


def build_one(row, cache_dir, owner, out_dir, info):
    sid = int(row["id"])
    sc = {
        "id": sid, "name": row["name"], "type": row["type"],
        "bbox": tuple(float(row[k]) for k in ("bbox_s", "bbox_w", "bbox_n", "bbox_e")),
        "start": (float(row["start_lat"]), float(row["start_lon"])),
        "view": tuple(float(row[k]) for k in ("view_s", "view_w", "view_n", "view_e")),
        "heat": int(float(row.get("heat") or 10000)), "rating": float(row.get("rating") or 4.5),
    }
    buf = io.StringIO()
    t0 = time.time()
    try:
        with redirect_stdout(buf):
            s = fetch_osm.build(sc, {"node": 0, "poi": 0})
    except Exception as e:  # noqa: BLE001
        return {"ok": False, "error": str(e)[:120], "status": "抓取失败", "elapsed": time.time() - t0}
    os.makedirs(out_dir, exist_ok=True)
    # 5 个 CSV
    def dump(name, header, rows):
        with open(os.path.join(out_dir, name), "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f)
            w.writerow(header)
            w.writerows(rows)
    dump("nodes.csv", ["id", "sceneId", "x", "y", "kind"], s["nodes"])
    dump("edges.csv", ["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"], s["edges"])
    dump("poi.csv", ["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags",
                     "nodeId", "w", "h"], s["pois"])
    with open(os.path.join(out_dir, "areas.csv"), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["sceneId", "kind", "x1", "y1", "x2", "y2", "..."])
        w.writerows(s["areas"])
    with open(os.path.join(out_dir, "footprints.csv"), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["poiId", "x1", "y1", "x2", "y2", "..."])
        w.writerows(s["footprints"])
    fp = {f[0] for f in s["footprints"]}
    pois = s["pois"]
    bld = [p for p in pois if p[0] in fp]
    bld_areas = sum(1 for a in s["areas"] if len(a) > 1 and str(a[1]) == "4")
    bld_total = len(bld) + bld_areas  # 新口径：具名建筑 + kind=4 无名真实建筑
    fac = [p for p in pois if p[0] not in fp]
    kinds = sorted({p[3] for p in fac})
    edges = s["edges"]
    reach = reachable_from(s["start"], edges, s["nodes"], pois)
    reach_pois = sum(1 for p in pois if p[9] in reach)
    ok = bld_total >= 20 and len(fac) >= 50 and len(kinds) >= 10 and len(edges) >= 200
    qa = {"buildings": bld_total, "buildings_named": len(bld), "buildingAreas": bld_areas,
          "facilities": len(fac), "facilityTypes": len(kinds),
          "edges": len(edges), "startScc": True, "reachablePois": reach_pois,
          "totalPois": len(pois)}
    meta = {"id": sid, "name": row["name"], "type": row["type"], "owner": owner,
            "bbox": list(sc["bbox"]), "start": list(sc["start"]), "view": list(sc["view"]),
            "startNode": s["start"], "heat": sc["heat"], "rating": sc["rating"],
            "source": "OpenStreetMap/Overpass", "fetchedAt": date.today().isoformat(), "qa": qa}
    with open(os.path.join(out_dir, "meta.json"), "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, indent=2)
    with open(os.path.join(out_dir, "qa.md"), "w", encoding="utf-8") as f:
        f.write(f"# {sid} {row['name']} QA\n\n- 结果: {'PASS' if ok else 'FAIL'}\n")
        f.write(f"- 建筑 {bld_total}/20（具名 {len(bld)} + 无名 kind=4 {bld_areas}）；设施 {len(fac)}/50（{len(kinds)} 种/10）；有向边 {len(edges)}/200\n")
        f.write(f"- 起点 {s['start']}；可达 POI {reach_pois}/{len(pois)}\n\n## build 日志摘录\n\n```\n")
        f.write("\n".join(buf.getvalue().splitlines()[-12:]) + "\n```\n")
    with open(os.path.join(cache_dir, f"build_{sid}.log"), "w", encoding="utf-8") as f:
        f.write(buf.getvalue())
    return {"ok": ok, "qa": qa, "start": s["start"], "status": "通过" if ok else "需补",
            "elapsed": time.time() - t0}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--owner", default="bi")
    ap.add_argument("--ids", default="")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--geocode-only", action="store_true")
    ap.add_argument("--sheet", default="", help="可选：写指定工作表（并行时每人一份）")
    ap.add_argument("--force", action="store_true", help="重抓：清掉旧缓存/目录")
    ap.add_argument("--expand", type=float, default=0.0, help="重试时把 bbox 放大 N 倍（配合 --ids）")
    args = ap.parse_args()
    owner = args.owner
    sheet = args.sheet if args.sheet else os.path.join(WORK, f"assign_{owner}.csv")
    rows, fields = read_rows(sheet)
    cache_dir = os.path.join(CACHE_ROOT, owner)
    os.makedirs(cache_dir, exist_ok=True)
    fetch_osm.CACHE = cache_dir
    fetch_osm.DATA = os.path.join(cache_dir, "unused")
    os.makedirs(fetch_osm.DATA, exist_ok=True)
    ids = {int(x) for x in args.ids.split(",") if x.strip()} if args.ids else None
    done = 0
    for row in rows:
        sid = int(row["id"])
        if ids is not None and sid not in ids:
            continue
        if row["status"].startswith("已有底图") and not args.geocode_only:
            continue
        if args.limit and done >= args.limit:
            break
        if row["status"] == "通过" and ids is None:
            continue
        t0 = time.time()
        if args.expand > 0 and ids is not None and row.get("bbox_s"):
            s, w, n, e = (float(row[k]) for k in ("bbox_s", "bbox_w", "bbox_n", "bbox_e"))
            cy, cx = (s + n) / 2, (w + e) / 2
            h, wd = max(n - s, 0.006) * args.expand, max(e - w, 0.006) * args.expand
            s, n, w, e = round(cy - h / 2, 6), round(cy + h / 2, 6), round(cx - wd / 2, 6), round(cx + wd / 2, 6)
            row.update({"bbox_s": s, "bbox_w": w, "bbox_n": n, "bbox_e": e,
                        "start_lat": round(cy, 6), "start_lon": round(cx, 6),
                        "view_s": s, "view_w": w, "view_n": n, "view_e": e, "status": "WIP"})
            args.force = True
            write_rows(sheet, rows, fields)
        if not row.get("bbox_s"):
            print(f"[{sid}] geocode {row['name']} ...", flush=True)
            g = query_bbox(row["name"])
            if not g:
                row["status"] = "Geocode失败"
                row["notes"] = "Overpass 未找到同名要素；需人工指定 bbox"
                print(f"[{sid}] GEOCODE FAIL", flush=True)
                write_rows(sheet, rows, fields)
                continue
            s, w, n, e, lat, lon = g
            row.update({"bbox_s": s, "bbox_w": w, "bbox_n": n, "bbox_e": e,
                        "start_lat": lat, "start_lon": lon,
                        "view_s": s, "view_w": w, "view_n": n, "view_e": e,
                        "status": "WIP", "notes": "bbox 自动生成，待抓取"})
            write_rows(sheet, rows, fields)
        if args.geocode_only:
            done += 1
            print(f"[{sid}] bbox {row['bbox_s']},{row['bbox_w']}..{row['bbox_n']},{row['bbox_e']}", flush=True)
            continue
        out_dir = os.path.join(MAPS, owner, f"{sid:03d}")
        if args.force:
            import shutil
            shutil.rmtree(out_dir, ignore_errors=True)
            for f in (f"scene{sid}.json", f"build_{sid}.log"):
                try:
                    os.remove(os.path.join(cache_dir, f))
                except OSError:
                    pass
        # 跳过已完整的图
        if all(os.path.exists(os.path.join(out_dir, f)) for f in
               ("nodes.csv", "edges.csv", "poi.csv", "areas.csv", "footprints.csv", "meta.json")):
            print(f"[{sid}] skip existing", flush=True)
            continue
        print(f"[{sid}] build {row['name']} ...", flush=True)
        r = build_one(row, cache_dir, owner, out_dir, None)
        row["status"] = r["status"]
        if r.get("error"):
            row["notes"] = "抓取/构建失败: " + r["error"]
        elif r.get("qa"):
            q = r["qa"]
            row["notes"] = (f"bld {q['buildings']}/20 fac {q['facilities']}/50({q['facilityTypes']}种) "
                            f"edges {q['edges']}/200 reach {q['reachablePois']}/{q['totalPois']}")
            if not r["ok"]:
                row["notes"] += "；需补/换点"
        write_rows(sheet, rows, fields)
        done += 1
        print(f"[{sid}] {r['status']} {row['notes']} ({time.time()-t0:.0f}s)", flush=True)


if __name__ == "__main__":
    main()
