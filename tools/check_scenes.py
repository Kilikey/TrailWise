# -*- coding: utf-8 -*-
"""场景数据体检：逐场景对照 PPT 第 9 页的下限，打印 PASS/FAIL。

  建筑 ≥ 20        （有真实轮廓的 POI 算建筑）
  服务设施 ≥ 10 种、≥ 50 个（其余 POI）
  有向边 ≥ 200
  场景总数 ≥ 200（整体）
  用户 ≥ 10（data/users.csv）
"""
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(os.path.dirname(HERE), "data")


def load(name):
    p = os.path.join(DATA, name)
    if not os.path.exists(p):
        return []
    with open(p, encoding="utf-8") as f:
        return list(csv.reader(f))[1:]


def main():
    scenes = load("scenes.csv")
    pois = load("poi.csv")
    edges = load("edges.csv")
    fps = {f[0] for f in load("footprints.csv")}
    users = load("users.csv")

    all_ok = True
    print("场景数: %d  （要求 ≥ 200）  %s" % (len(scenes), "PASS" if len(scenes) >= 200 else "FAIL"))
    if len(scenes) < 200:
        all_ok = False

    for s in scenes:
        sid = s[0]
        ps = [p for p in pois if p[1] == sid]
        es = [e for e in edges if e[0] == sid]
        bld = [p for p in ps if p[0] in fps]
        fac = [p for p in ps if p[0] not in fps]
        kinds = sorted(set(int(p[3]) for p in fac))
        ok_b = len(bld) >= 20
        ok_k = len(kinds) >= 10
        ok_n = len(fac) >= 50
        ok_e = len(es) >= 200
        ok = ok_b and ok_k and ok_n and ok_e
        all_ok = all_ok and ok
        print("  %-12s 建筑 %3d %s  设施 %3d %s（%2d 种 %s）  边 %5d %s   => %s" % (
            s[1], len(bld), "PASS" if ok_b else "FAIL",
            len(fac), "PASS" if ok_n else "FAIL", len(kinds), "PASS" if ok_k else "FAIL",
            len(es), "PASS" if ok_e else "FAIL", "PASS" if ok else "FAIL"))

    u_ok = len(users) >= 10
    print("用户数: %d  （要求 ≥ 10）  %s" % (len(users), "PASS" if u_ok else "FAIL（users.csv 还没有）"))
    all_ok = all_ok and u_ok

    print("总体:", "PASS" if all_ok else "FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
