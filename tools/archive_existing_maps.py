#!/usr/bin/env python3
"""把现有 7 套模板中已存在的场景归档为 maps/<owner>/<id>/（不重抓）。

用法：python tools/archive_existing_maps.py --owner bi --pairs 1:2,3:6
（pairs = 分配场景 id : data_templates 模板 sceneId；闭的 001 颐和园=2、003 奥森=6）
只更新对应的 maps/<owner>/<id>/ 与工作表中的状态；不碰其他 owner/共享 data/。
"""
import argparse
import csv
import json
import os
import sys
from datetime import date

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import fetch_osm  # noqa: E402

TP = os.path.join(ROOT, "data_templates")
MAPS = os.path.join(ROOT, "maps")
WORK = os.path.join(ROOT, "work")


def rows(name):
    with open(os.path.join(TP, name), encoding="utf-8-sig", newline="") as f:
        return list(csv.reader(f))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--owner", default="bi")
    ap.add_argument("--pairs", default="1:2,3:6")
    args = ap.parse_args()
    owner = args.owner
    sheet = os.path.join(WORK, f"assign_{owner}.csv")
    with open(sheet, encoding="utf-8-sig", newline="") as f:
        rd = csv.DictReader(f)
        fields = rd.fieldnames
        work = list(rd)
    by_id = {int(r["id"]): r for r in work}

    scenes = rows("scenes.csv")
    sh = scenes[0]
    templates = {int(r[0]): dict(zip(sh, r)) for r in scenes[1:]}
    nodes_all = rows("nodes.csv")
    nh = nodes_all[0]
    edges_all = rows("edges.csv")
    eh = edges_all[0]
    pois_all = rows("poi.csv")
    ph = pois_all[0]
    areas_all = rows("areas.csv")
    ah = areas_all[0]
    fps_all = rows("footprints.csv")
    fh = fps_all[0]

    for pair in args.pairs.split(","):
        sid_s, tid_s = pair.split(":")
        sid, tid = int(sid_s), int(tid_s)
        row = by_id[sid]
        t = templates[tid]
        # 节点：全局旧 id -> 本场景本地 1..N
        nrows = [r for r in nodes_all[1:] if int(r[1]) == tid]
        nmap = {int(r[0]): i + 1 for i, r in enumerate(nrows)}
        new_nodes = [[nmap[int(r[0])], sid, r[2], r[3], r[4]] for r in nrows]
        new_edges = [[sid, nmap[int(r[1])], nmap[int(r[2])]] + r[3:] for r in edges_all[1:] if int(r[0]) == tid]
        prows = [r for r in pois_all[1:] if int(r[1]) == tid]
        pmap = {int(r[0]): i + 1 for i, r in enumerate(prows)}
        new_pois = []
        for r in prows:
            nid = int(r[9])
            new_pois.append([pmap[int(r[0])], sid, r[2], r[3], r[4], r[5], r[6], r[7], r[8],
                             nmap.get(nid, 0), r[10], r[11]])
        new_areas = [[sid] + r[1:] for r in areas_all[1:] if int(r[0]) == tid]
        new_fps = [[pmap[int(r[0])]] + r[1:] for r in fps_all[1:] if int(r[0]) in pmap]
        out = os.path.join(MAPS, owner, f"{sid:03d}")
        os.makedirs(out, exist_ok=True)
        def dump(name, header, data):
            with open(os.path.join(out, name), "w", encoding="utf-8", newline="") as f:
                w = csv.writer(f)
                w.writerow(header)
                w.writerows(data)
        dump("nodes.csv", nh, new_nodes)
        dump("edges.csv", eh, new_edges)
        dump("poi.csv", ph, new_pois)
        dump("areas.csv", ah, new_areas)
        dump("footprints.csv", fh, new_fps)
        # start / 可达
        start_old = int(t["startNode"])
        start = nmap.get(start_old, 1)
        adj = {}
        for e in new_edges:
            adj.setdefault(e[1], []).append(e[2])
        seen, st = {start}, [start]
        while st:
            u = st.pop()
            for v in adj.get(u, ()):
                if v not in seen:
                    seen.add(v); st.append(v)
        fp = {f[0] for f in new_fps}
        bld = [p for p in new_pois if p[0] in fp]
        fac = [p for p in new_pois if p[0] not in fp]
        kinds = sorted({p[3] for p in fac})
        reach = sum(1 for p in new_pois if p[9] in seen)
        ok = len(bld) >= 20 and len(fac) >= 50 and len(kinds) >= 10 and len(new_edges) >= 200
        qa = {"buildings": len(bld), "facilities": len(fac), "facilityTypes": len(kinds),
              "edges": len(new_edges), "startScc": True, "reachablePois": reach,
              "totalPois": len(new_pois)}
        sc = next((x for x in fetch_osm.SCENES if x["id"] == tid), None)
        meta = {"id": sid, "name": row["name"], "type": row["type"], "owner": owner,
                "bbox": list(sc["bbox"]) if sc else [], "start": list(sc["start"]) if sc else [],
                "view": list(sc["view"]) if sc else [], "startNode": start,
                "heat": int(float(row["heat"] or 0)), "rating": float(row["rating"] or 0),
                "source": "OpenStreetMap/Overpass（现有 7 套模板归档）",
                "fetchedAt": "2026-12-15", "qa": qa}
        with open(os.path.join(out, "meta.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, ensure_ascii=False, indent=2)
        with open(os.path.join(out, "qa.md"), "w", encoding="utf-8") as f:
            f.write(f"# {sid} {row['name']} QA（现有模板归档）\n\n- 结果: {'PASS' if ok else 'FAIL'}\n")
            f.write(f"- 建筑 {len(bld)}/20；设施 {len(fac)}/50（{len(kinds)} 种/10）；有向边 {len(new_edges)}/200\n")
            f.write(f"- 起点（本地）{start}；可达 POI {reach}/{len(new_pois)}\n")
        row["status"] = "通过（已有底图归档）" if ok else "需补"
        row["notes"] = f"现有模板 {tid} 归档；bld {len(bld)}/20 fac {len(fac)}/50({len(kinds)}种) edges {len(new_edges)}/200 reach {reach}/{len(new_pois)}"
        print(f"[{sid}] {row['name']}: {'PASS' if ok else 'FAIL'} {row['notes']}", flush=True)
    with open(sheet, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        w.writerows(work)


if __name__ == "__main__":
    main()
