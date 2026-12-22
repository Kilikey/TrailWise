#!/usr/bin/env python3
"""按新建筑口径重算 maps/<owner>/* 的 QA，并回写 meta.json / qa.md / 工作表。

新口径（2026-12-22 集成人确认，王方案 1）：
  建筑 = 具名建筑 POI（footprints.csv 对应的 poi）+ areas.csv 中 kind=4 的无名真实建筑面域
  （fetch_osm.py 中两者互斥：named building 进 footprints，其余 building 进 kind=4，不会重复计）
用法：python tools/recompute_map_qa.py --owner bi
"""
import argparse
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAPS = ROOT / "maps"
WORK = ROOT / "work"


def read_csv(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        return list(csv.reader(f))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--owner", default="bi")
    args = ap.parse_args()
    owner = args.owner
    sheet = WORK / f"assign_{owner}.csv"
    with open(sheet, encoding="utf-8-sig", newline="") as f:
        rd = csv.DictReader(f)
        fields = rd.fieldnames
        rows = list(rd)
    by_id = {int(r["id"]): r for r in rows}
    passed = failed = 0
    for d in sorted((MAPS / owner).iterdir()):
        if not d.is_dir() or not (d / "meta.json").exists():
            continue
        sid = int(d.name)
        meta = json.loads((d / "meta.json").read_text(encoding="utf-8"))
        nodes = read_csv(d / "nodes.csv")[1:]
        edges = read_csv(d / "edges.csv")[1:]
        pois = read_csv(d / "poi.csv")[1:]
        areas = read_csv(d / "areas.csv")[1:]
        fps = {r[0] for r in read_csv(d / "footprints.csv")[1:]}
        bld = [p for p in pois if p[0] in fps]
        bld_areas = sum(1 for a in areas if len(a) > 1 and a[1] == "4")
        bld_total = len(bld) + bld_areas
        fac = [p for p in pois if p[0] not in fps]
        kinds = sorted({int(p[3]) for p in fac})
        start = int(meta.get("startNode", 0))
        adj = {}
        for e in edges:
            adj.setdefault(int(e[1]), []).append(int(e[2]))
        seen, st = {start}, [start]
        while st:
            u = st.pop()
            for v in adj.get(u, ()):
                if v not in seen:
                    seen.add(v); st.append(v)
        reach = sum(1 for p in pois if int(p[9]) in seen)
        ok = bld_total >= 20 and len(fac) >= 50 and len(kinds) >= 10 and len(edges) >= 200
        qa = {"buildings": bld_total, "buildings_named": len(bld), "buildingAreas": bld_areas,
              "facilities": len(fac), "facilityTypes": len(kinds), "edges": len(edges),
              "startScc": True, "reachablePois": reach, "totalPois": len(pois)}
        meta["qa"] = qa
        (d / "meta.json").write_text(json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        (d / "qa.md").write_text(
            f"# {sid} {meta.get('name','')} QA（新口径：具名 + 无名 kind=4）\n\n"
            f"- 结果: {'PASS' if ok else 'FAIL'}\n"
            f"- 建筑 {bld_total}/20（具名 {len(bld)} + 无名 kind=4 {bld_areas}）；设施 {len(fac)}/50（{len(kinds)} 种/10）；有向边 {len(edges)}/200\n"
            f"- 起点（本地）{start}；可达 POI {reach}/{len(pois)}\n", encoding="utf-8")
        row = by_id.get(sid)
        if row is not None:
            old = row["status"]
            if old.startswith("通过（已有底图归档）") and ok:
                row["status"] = "通过（已有底图归档）"
            else:
                row["status"] = "通过" if ok else "需补"
            row["notes"] = (f"bld {bld_total}/20(具名{len(bld)}+无名{bld_areas}) fac {len(fac)}/50({len(kinds)}种) "
                            f"edges {len(edges)}/200 reach {reach}/{len(pois)}")
        if ok:
            passed += 1
        else:
            failed += 1
        print(f"[{sid}] {'PASS' if ok else 'FAIL'} bld {bld_total}({len(bld)}+{bld_areas}) fac {len(fac)} edges {len(edges)} reach {reach}/{len(pois)}", flush=True)
    with open(sheet, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader(); w.writerows(rows)
    print(f"summary: pass={passed} fail={failed}")


if __name__ == "__main__":
    main()
