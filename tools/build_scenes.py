# -*- coding: utf-8 -*-
"""把 data_templates/ 的模板场景按场景元数据实例化到 data/。

管线：
  tools/fetch_osm.py       -> data_templates/（真实模板，7 套）
  tools/scenes_meta_*.csv  -> 每个场景一行 name,type,template,heat,rating
  tools/build_scenes.py    -> data/（210 个场景，全局唯一 id）
  tools/build_congestion.py -> data/congestion.csv（F6 时变拥挤度 96 片）
  tools/check_scenes.py    -> 体检，必须总体 PASS

规则：
  - 场景 id = 1..N，按 meta 文件顺序（scenes_meta_bi.csv → _shi.csv → _wang.csv）
  - 复制模板的 nodes / edges / pois / areas / footprints，重新分配全局 id
  - 场景名、类型、heat、rating 来自 meta；template 必须是 data_templates 里存在的模板名
  - 实例扰动（固定种子 = 场景 id，可复现）：
      POI 热度 ×[0.8,1.2]、POI 评分 ±0.2、边拥挤度 ×[0.9,1.1]
  - 流式写出，不把 210 个场景全部放内存
"""
import csv
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TEMPLATES = os.path.join(ROOT, "data_templates")
DATA = os.path.join(ROOT, "data")
META_FILES = ["scenes_meta_bi.csv", "scenes_meta_shi.csv", "scenes_meta_wang.csv"]

SCENE_HEADER = ["id", "name", "type", "startNode", "heat", "rating",
                "viewMinX", "viewMinY", "viewMaxX", "viewMaxY"]
NODE_HEADER = ["id", "sceneId", "x", "y", "kind"]
EDGE_HEADER = ["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"]
POI_HEADER = ["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags",
              "nodeId", "w", "h"]
AREA_HEADER = ["sceneId", "kind", "x1", "y1", "x2", "y2", "..."]
FP_HEADER = ["poiId", "x1", "y1", "x2", "y2", "..."]


def read_csv(path):
    with open(path, newline="", encoding="utf-8-sig") as f:
        return list(csv.reader(f))


def load_meta():
    rows = []
    seen = set()
    for fn in META_FILES:
        path = os.path.join(HERE, fn)
        if not os.path.exists(path):
            raise SystemExit("缺少 %s" % path)
        data = read_csv(path)
        if not data:
            raise SystemExit("%s 是空的" % fn)
        header = [c.strip() for c in data[0]]
        if header[:5] != ["name", "type", "template", "heat", "rating"]:
            raise SystemExit("%s 表头不对: %s" % (fn, header))
        for line_no, r in enumerate(data[1:], start=2):
            if not any(x.strip() for x in r):
                continue
            r = [x.strip() for x in (r + [""] * 5)][:5]
            name, typ, template, heat, rating = r
            if not all([name, typ, template, heat, rating]):
                raise SystemExit(
                    "%s 第 %d 行字段不全（name/type/template/heat/rating 都要填）: %s"
                    % (fn, line_no, r))
            if name in seen:
                raise SystemExit("场景名重复: %s（%s 第 %d 行）" % (name, fn, line_no))
            seen.add(name)
            try:
                float(heat)
                float(rating)
            except ValueError:
                raise SystemExit("%s 第 %d 行 heat/rating 不是数字: %s" % (fn, line_no, r[3:5]))
            rows.append(dict(name=name, type=typ, template=template, heat=heat, rating=rating))
    if len(rows) < 200:
        raise SystemExit("场景元数据只有 %d 行，要求 ≥200（当前计划 210）" % len(rows))
    return rows


def load_templates():
    tpath = os.path.join(TEMPLATES, "scenes.csv")
    if not os.path.exists(tpath):
        raise SystemExit("没有 data_templates/scenes.csv，先运行 tools/fetch_osm.py")
    scenes = {}
    by_name = {}
    for r in read_csv(tpath)[1:]:
        tid = int(r[0])
        scenes[tid] = dict(id=tid, name=r[1], type=r[2], startNode=int(r[3]),
                           heat=r[4], rating=r[5], view=r[6:10],
                           nodes=[], edges=[], pois=[], areas=[], footprints=[])
        by_name[r[1]] = scenes[tid]

    for r in read_csv(os.path.join(TEMPLATES, "nodes.csv"))[1:]:
        scenes[int(r[1])]["nodes"].append(r)
    for r in read_csv(os.path.join(TEMPLATES, "edges.csv"))[1:]:
        scenes[int(r[0])]["edges"].append(r)
    poi_scene = {}
    for r in read_csv(os.path.join(TEMPLATES, "poi.csv"))[1:]:
        sid = int(r[1])
        scenes[sid]["pois"].append(r)
        poi_scene[int(r[0])] = sid
    for r in read_csv(os.path.join(TEMPLATES, "areas.csv"))[1:]:
        scenes[int(r[0])]["areas"].append(r)
    for r in read_csv(os.path.join(TEMPLATES, "footprints.csv"))[1:]:
        sid = poi_scene.get(int(r[0]))
        if sid is not None:
            scenes[sid]["footprints"].append(r)

    for t in scenes.values():
        if not t["nodes"] or not t["edges"] or not t["pois"]:
            raise SystemExit("模板 %s 数据不完整" % t["name"])
    return scenes, by_name


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def main():
    meta = load_meta()
    scenes, by_name = load_templates()
    missing = sorted({m["template"] for m in meta} - set(by_name))
    if missing:
        raise SystemExit("meta 里引用了不存在的模板: %s（已有: %s）"
                         % (missing, sorted(by_name)))

    os.makedirs(DATA, exist_ok=True)
    files = {}
    writers = {}
    for fn, header in (("scenes.csv", SCENE_HEADER), ("nodes.csv", NODE_HEADER),
                       ("edges.csv", EDGE_HEADER), ("poi.csv", POI_HEADER),
                       ("areas.csv", AREA_HEADER), ("footprints.csv", FP_HEADER)):
        f = open(os.path.join(DATA, fn), "w", newline="", encoding="utf-8")
        files[fn] = f
        w = csv.writer(f)
        w.writerow(header)
        writers[fn] = w

    next_node = 1
    next_poi = 1
    total_nodes = total_edges = total_pois = total_areas = total_fps = 0
    min_bld, min_fac, min_kinds = 10 ** 9, 10 ** 9, 10 ** 9
    bad = []

    try:
        for sid, m in enumerate(meta, start=1):
            t = by_name[m["template"]]
            if t["type"] != m["type"]:
                raise SystemExit("场景 %s 的 type=%s 与模板 %s 的 type=%s 不一致"
                                 % (m["name"], m["type"], t["name"], t["type"]))
            rnd = random.Random(5000 + sid)

            nmap = {}
            for row in t["nodes"]:
                old = int(row[0])
                nmap[old] = next_node
                writers["nodes.csv"].writerow([next_node, sid, row[2], row[3], row[4]])
                next_node += 1

            for row in t["edges"]:
                frm = nmap.get(int(row[1]))
                to = nmap.get(int(row[2]))
                if frm is None or to is None:
                    raise SystemExit("模板 %s 的边引用了不存在的节点" % t["name"])
                cong = clamp(float(row[5]) * rnd.uniform(0.9, 1.1), 0.3, 1.0)
                writers["edges.csv"].writerow(
                    [sid, frm, to, row[3], row[4], "%.3f" % cong, row[6], row[7]])

            pmap = {}
            fp_old = {int(r[0]) for r in t["footprints"]}
            all_poi_ids = {int(r[0]) for r in t["pois"]}
            valid_bld = fp_old & all_poi_ids          # 去掉模板里孤儿的轮廓引用
            cats = {int(r[3]) for r in t["pois"] if int(r[0]) not in valid_bld}
            for row in t["pois"]:
                old = int(row[0])
                node = nmap.get(int(row[9]))
                if node is None:
                    raise SystemExit("模板 %s 的 POI %s 引用了不存在的节点" % (t["name"], row[2]))
                pmap[old] = next_poi
                heat = max(1, int(round(float(row[6]) * rnd.uniform(0.8, 1.2))))
                rating = clamp(float(row[7]) + rnd.uniform(-0.2, 0.2), 3.5, 5.0)
                writers["poi.csv"].writerow(
                    [next_poi, sid, row[2], row[3], row[4], row[5],
                     heat, "%.1f" % rating, row[8], node, row[10], row[11]])
                next_poi += 1

            for row in t["areas"]:
                writers["areas.csv"].writerow([sid] + row[1:])
            for row in t["footprints"]:
                np = pmap.get(int(row[0]))
                if np is not None:
                    writers["footprints.csv"].writerow([np] + row[1:])

            start = nmap.get(t["startNode"])
            if start is None:
                raise SystemExit("模板 %s 的 startNode 不存在" % t["name"])
            writers["scenes.csv"].writerow(
                [sid, m["name"], m["type"], start, m["heat"], m["rating"]] + t["view"])

            n_bld = len(valid_bld)
            n_fac = len(t["pois"]) - n_bld
            n_kinds = len(cats)
            min_bld = min(min_bld, n_bld)
            min_fac = min(min_fac, n_fac)
            min_kinds = min(min_kinds, n_kinds)
            if n_bld < 20 or n_fac < 50 or n_kinds < 10:
                bad.append("%d %s（建筑 %d / 设施 %d / 种类 %d）"
                           % (sid, m["name"], n_bld, n_fac, n_kinds))
            total_nodes += len(t["nodes"])
            total_edges += len(t["edges"])
            total_pois += len(t["pois"])
            total_areas += len(t["areas"])
            total_fps += len(t["footprints"])
            if sid % 50 == 0:
                print("  已生成 %d / %d 场景 ..." % (sid, len(meta)), flush=True)
    finally:
        for f in files.values():
            f.close()

    print("生成完成：场景 %d，节点 %d，有向边 %d，POI %d，面域 %d，轮廓 %d"
          % (len(meta), total_nodes, total_edges, total_pois, total_areas, total_fps))
    print("每场景最小值：建筑 %d，服务设施 %d，设施种类 %d" % (min_bld, min_fac, min_kinds))
    if bad:
        print("有 %d 个场景不达标（先修模板）：" % len(bad))
        for b in bad[:10]:
            print("   ", b)
        return 1
    print("全部场景达到数据下限（建筑≥20、设施≥50、设施种类≥10）")
    print("下一步：python tools/build_congestion.py && python tools/check_scenes.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
