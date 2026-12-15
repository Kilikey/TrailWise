# -*- coding: utf-8 -*-
"""按模板类型把 210 个场景的 template 列自动分配/补齐。

规则：
  - 模板从 data_templates/scenes.csv 读取（name, type）。
  - --force：重新分配所有行；否则只填空白/无效的 template，保留已有有效值。
  - 场景名与模板同名（或固定别名）→ 用对应模板；
  - 其余同类型场景 → 分给当前使用次数最少的模板（尽量均衡、结果确定）。
  - 不修改 name/type/heat/rating 和行顺序。

用法：
  python tools/assign_templates.py            # 只补空白
  python tools/assign_templates.py --force    # 重新均衡分配
"""
import collections
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TEMPLATES = os.path.join(ROOT, "data_templates", "scenes.csv")
META_FILES = ["scenes_meta_bi.csv", "scenes_meta_shi.csv", "scenes_meta_wang.csv"]
ALIASES = {"北京邮电大学(西土城校区)": "北邮西土城校区"}


def read_csv(path):
    with open(path, newline="", encoding="utf-8-sig") as f:
        return list(csv.reader(f))


def main():
    force = "--force" in sys.argv
    if not os.path.exists(TEMPLATES):
        raise SystemExit("缺少 data_templates/scenes.csv；先运行 tools/fetch_osm.py")

    names_by_type = collections.OrderedDict()
    order = {}
    for r in read_csv(TEMPLATES)[1:]:
        tid, name, typ = int(r[0]), r[1], r[2]
        names_by_type.setdefault(typ, []).append(name)
        order[name] = tid

    files = []
    kept = 0
    pending = []
    counts = collections.Counter()
    for fn in META_FILES:
        path = os.path.join(HERE, fn)
        if not os.path.exists(path):
            raise SystemExit("缺少 %s" % path)
        data = read_csv(path)
        header = [c.strip() for c in data[0]]
        if header[:5] != ["name", "type", "template", "heat", "rating"]:
            raise SystemExit("%s 表头不对: %s" % (fn, header))
        rows = []
        for idx, r in enumerate(data[1:], start=2):
            if not any(x.strip() for x in r):
                continue
            r = [x.strip() for x in (r + [""] * 5)][:5]
            name, typ, tpl = r[0], r[1], r[2]
            cands = names_by_type.get(typ)
            if not cands:
                raise SystemExit("没有 %s 类型的模板，无法分配场景 %s" % (typ, name))
            alias = ALIASES.get(name, name)
            alias_ok = alias in cands
            if (not force) and tpl in cands and tpl != "":
                assigned = tpl
                kept += 1
            elif alias_ok:
                assigned = alias
            else:
                pending.append((fn, idx, r, typ))
                continue
            counts[(typ, assigned)] += 1
            rows.append((idx, r, assigned))
        files.append((fn, header, data, rows))

    for fn, idx, r, typ in pending:
        cands = names_by_type[typ]
        best = min(cands, key=lambda t: (counts[(typ, t)], order.get(t, 10**9)))
        counts[(typ, best)] += 1
        for f in files:
            if f[0] == fn:
                f[3].append((idx, r, best))
                break

    for fn, header, data, rows in files:
        out = [header]
        for idx, r, tpl in sorted(rows, key=lambda x: x[0]):
            out.append([r[0], r[1], tpl, r[3], r[4]])
        with open(os.path.join(HERE, fn), "w", newline="", encoding="utf-8-sig") as f:
            csv.writer(f).writerows(out)
        print("写入 %s：%d 行" % (fn, len(out) - 1))

    print("保留原有有效 template：%d 行；重新分配：%d 行" % (kept, len(pending)))
    for typ, cands in names_by_type.items():
        print("[%s]" % typ)
        for t in cands:
            print("  %-14s %d" % (t, counts[(typ, t)]))


if __name__ == "__main__":
    main()
