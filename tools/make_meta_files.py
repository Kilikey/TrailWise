# -*- coding: utf-8 -*-
"""按 owner 把 tools/scene_names_start.csv 拆成三个人的场景元数据文件。

规则：
  - 只生成“不存在”的文件（除非 --force），避免覆盖已经填好的内容；
  - template / heat / rating 留空，由各自负责人填；
  - 命名：闭→scenes_meta_bi.csv，石→scenes_meta_shi.csv，王→scenes_meta_wang.csv。
"""
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
NAMES = os.path.join(HERE, "scene_names_start.csv")
MAP = {"闭": "bi", "石": "shi", "王": "wang"}


def main():
    force = "--force" in sys.argv
    with open(NAMES, encoding="utf-8-sig") as f:
        rows = list(csv.DictReader(f))

    for owner, tag in MAP.items():
        mine = [r for r in rows if r["owner"] == owner]
        out = os.path.join(HERE, "scenes_meta_%s.csv" % tag)
        if os.path.exists(out) and not force:
            print("skip (exists):", os.path.basename(out), "（加 --force 才覆盖）")
            continue
        with open(out, "w", encoding="utf-8-sig", newline="") as f:
            w = csv.writer(f)
            w.writerow(["name", "type", "template", "heat", "rating"])
            for r in mine:
                w.writerow([r["name"], r["type"], "", "", ""])
        print("written:", os.path.basename(out), len(mine), "rows")
    print("下一步：各自填 template（模板名）/ heat / rating，然后跑 tools/build_scenes.py")


if __name__ == "__main__":
    main()
