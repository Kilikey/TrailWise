#!/usr/bin/env python3
"""生成 210 个独立地图的工作分配表（每人 70 个场景，ID 1..210）。

输入：tools/scene_names_start.csv（210 个真实场景名，70/70/70）
      tools/scenes_meta_{bi,shi,wang}.csv（heat/rating）
输出：work/scene_work_210.csv、work/assign_{bi,shi,wang}.csv、work/owners.csv

规则：闭=1..70（bi）、石=71..140（shi）、王=141..210（wang）；ID 与当前 main 的
data/scenes.csv 一致（已核对）；重复运行不会改已有进度（只重写空白表）。
"""
import csv
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, "work")
OWNERS = [
    # code, 显示名, 起始 id, meta 文件
    ("bi", "闭", 1, "scenes_meta_bi.csv"),
    ("shi", "石", 71, "scenes_meta_shi.csv"),
    ("wang", "王", 141, "scenes_meta_wang.csv"),
]
# 现有 7 套真实模板（可直接归档，不必重新抓 OSM）
EXISTING = {
    "北邮西土城校区", "北京邮电大学(西土城校区)", "颐和园", "圆明园", "天坛公园",
    "清华大学", "奥林匹克森林公园", "北海公园",
}
COLS_OWNER = ["id", "name", "type", "dir", "bbox_s", "bbox_w", "bbox_n", "bbox_e",
              "start_lat", "start_lon", "view_s", "view_w", "view_n", "view_e",
              "heat", "rating", "status", "notes"]


def read_csv(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def main():
    os.makedirs(WORK, exist_ok=True)
    names = read_csv(os.path.join(ROOT, "tools", "scene_names_start.csv"))
    assert len(names) == 210, f"需要 210 个场景名，当前 {len(names)}"
    by_owner = {}
    for code, owner, _, _ in OWNERS:
        by_owner[owner] = [r for r in names if r["owner"] == owner]
        assert len(by_owner[owner]) == 70, f"{owner} 应为 70 个，当前 {len(by_owner[owner])}"

    meta = {}
    for code, _, _, mf in OWNERS:
        for r in read_csv(os.path.join(ROOT, "tools", mf)):
            meta[r["name"]] = (r.get("heat", ""), r.get("rating", ""))

    common = []
    owner_rows = {}
    for code, owner, start, _ in OWNERS:
        rows = []
        for i, r in enumerate(by_owner[owner]):
            sid = start + i
            name = r["name"]
            d = f"maps/{code}/{sid:03d}"
            heat, rating = meta.get(name, ("", ""))
            existing = name in EXISTING
            status = "已有底图待归档" if existing else "TODO"
            note = "现有 7 套模板之一；归档到本目录并验收" if existing else "填 bbox/start/view；抓 OSM 后补 QA"
            common.append({"id": sid, "owner": owner, "owner_code": code, "name": name,
                           "type": r["type"], "dir": d, "branch": f"feat/maps-{code}",
                           "status": status, "notes": note})
            rows.append({"id": sid, "name": name, "type": r["type"], "dir": d,
                         "bbox_s": "", "bbox_w": "", "bbox_n": "", "bbox_e": "",
                         "start_lat": "", "start_lon": "",
                         "view_s": "", "view_w": "", "view_n": "", "view_e": "",
                         "heat": heat, "rating": rating, "status": status, "notes": note})
        owner_rows[code] = rows

    common.sort(key=lambda x: x["id"])
    assert [r["id"] for r in common] == list(range(1, 211))
    assert len({r["name"] for r in common}) == 210

    with open(os.path.join(WORK, "owners.csv"), "w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f)
        w.writerow(["owner_code", "owner", "id_start", "id_end", "branch", "assign_file", "map_dir"])
        for code, owner, start, _ in OWNERS:
            w.writerow([code, owner, start, start + 69, f"feat/maps-{code}",
                        f"work/assign_{code}.csv", f"maps/{code}"])
    with open(os.path.join(WORK, "scene_work_210.csv"), "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["id", "owner", "owner_code", "name", "type", "dir", "branch", "status", "notes"])
        w.writeheader()
        w.writerows(common)
    for code, rows in owner_rows.items():
        with open(os.path.join(WORK, f"assign_{code}.csv"), "w", encoding="utf-8-sig", newline="") as f:
            w = csv.DictWriter(f, fieldnames=COLS_OWNER)
            w.writeheader()
            w.writerows(rows)
        print(f"assign_{code}.csv: {len(rows)} 行")
    print("scene_work_210.csv: 210 行；owners.csv: 3 行")


if __name__ == "__main__":
    main()
