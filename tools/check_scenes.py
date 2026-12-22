# -*- coding: utf-8 -*-
"""场景数据体检：逐场景对照 PPT 第 9 页的下限，打印 PASS/FAIL。

  建筑 ≥ 20        （有真实轮廓的 POI 算建筑）
  服务设施 ≥ 10 种、≥ 50 个（其余 POI）
  有向边 ≥ 200
  场景总数 ≥ 200（整体，--templates 模式不要求）
  用户 ≥ 10（data/users.csv；当前 12 个账号；登录/注册已在 F15 接入）
  Poi.tags 为 8 位兴趣掩码（0..255）
  建筑口径：具名建筑 POI（footprints）+ areas.csv 中 kind=4 的无名真实建筑面域（互斥，不重复计）
  data/congestion.csv：210 场景 × 3 roadType × 96 时间片（F6）
  data/diaries.csv：≥ 20 条日记，作者/目的地/兴趣/媒体路径/comp 存档合法（F10–F14）

用法：
  python tools/check_scenes.py                 # 检查 data/（210 个场景 + 用户）
  python tools/check_scenes.py --all           # 打印每个场景
  python tools/check_scenes.py --dir data_templates --templates   # 只检查模板
"""
import argparse
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DEFAULT_DIR = os.path.join(ROOT, "data")


def load(base, name):
    p = os.path.join(base, name)
    if not os.path.exists(p):
        return []
    with open(p, encoding="utf-8-sig") as f:
        return list(csv.reader(f))[1:]


def main():
    ap = argparse.ArgumentParser(description="场景数据体检")
    ap.add_argument("--dir", default="data", help="数据目录（相对仓库根或绝对路径）")
    ap.add_argument("--templates", action="store_true", help="模板模式：不要求场景总数与用户数")
    ap.add_argument("--all", action="store_true", help="打印每个场景（默认只打印不达标的）")
    args = ap.parse_args()

    base = args.dir if os.path.isabs(args.dir) else os.path.join(ROOT, args.dir)
    if not os.path.isdir(base):
        print("目录不存在:", base)
        return 1

    scenes = load(base, "scenes.csv")
    pois = load(base, "poi.csv")
    edges = load(base, "edges.csv")
    fps = {f[0] for f in load(base, "footprints.csv")}
    areas = load(base, "areas.csv")
    unnamed_buildings = {}
    for a in areas:
        if len(a) >= 2 and a[1].strip() == "4":
            unnamed_buildings[a[0]] = unnamed_buildings.get(a[0], 0) + 1
    users = load(base, "users.csv")
    congestion = load(base, "congestion.csv")
    diaries = load(base, "diaries.csv")

    print("目录: %s%s" % (base, "  [模板模式]" if args.templates else ""))
    need_count = not args.templates
    all_ok = True
    if need_count:
        count_ok = len(scenes) >= 200
        print("场景数: %d  （要求 ≥ 200）  %s" % (len(scenes), "PASS" if count_ok else "FAIL"))
        all_ok = all_ok and count_ok
    else:
        print("场景数: %d" % len(scenes))

    passed = 0
    failed = 0
    for s in scenes:
        sid = s[0]
        ps = [p for p in pois if p[1] == sid]
        es = [e for e in edges if e[0] == sid]
        bld = [p for p in ps if p[0] in fps]
        bld_unnamed = unnamed_buildings.get(sid, 0)
        bld_total = len(bld) + bld_unnamed
        fac = [p for p in ps if p[0] not in fps]
        kinds = sorted(set(int(p[3]) for p in fac))
        ok_b = bld_total >= 20
        ok_k = len(kinds) >= 10
        ok_n = len(fac) >= 50
        ok_e = len(es) >= 200
        ok = ok_b and ok_k and ok_n and ok_e
        all_ok = all_ok and ok
        if ok:
            passed += 1
        else:
            failed += 1
        if args.all or not ok or len(scenes) <= 12:
            print("  %-14s 建筑 %3d（具名 %2d+无名 %2d） %s  设施 %3d %s（%2d 种 %s）  边 %5d %s   => %s" % (
                s[1], bld_total, len(bld), bld_unnamed, "PASS" if ok_b else "FAIL",
                len(fac), "PASS" if ok_n else "FAIL", len(kinds), "PASS" if ok_k else "FAIL",
                len(es), "PASS" if ok_e else "FAIL", "PASS" if ok else "FAIL"))
    print("场景体检: %d PASS / %d FAIL" % (passed, failed))

    bad_tags = 0
    for p in pois:
        try:
            t = int(p[8])
        except (IndexError, ValueError):
            bad_tags += 1
            continue
        if t < 0 or t > 255:
            bad_tags += 1
    if bad_tags:
        print("兴趣标签: %d 个 POI 的 tags 不在 0..255  FAIL" % bad_tags)
        all_ok = False
    else:
        print("兴趣标签: %d 个 POI 的 tags 均为 8 位掩码  PASS" % len(pois))

    if not args.templates:
        if not users:
            print("用户数: 0  （要求 ≥ 10）  WARN：users.csv 还没有，可运行 tools/make_users.py 生成")
        else:
            u_ok = len(users) >= 10
            print("用户数: %d  （要求 ≥ 10）  %s" % (len(users), "PASS" if u_ok else "FAIL"))
            all_ok = all_ok and u_ok

        expected = {(s[0], str(rt), str(sl)) for s in scenes
                    for rt in range(3) for sl in range(96)}
        seen = set()
        bad_cong = 0
        fmin, fmax = 9.0, 0.0
        for row in congestion:
            if len(row) < 4:
                bad_cong += 1
                continue
            key = (row[0], row[1], row[2])
            if key in seen or key not in expected:
                bad_cong += 1
                continue
            seen.add(key)
            try:
                factor = float(row[3])
            except ValueError:
                bad_cong += 1
                continue
            if factor <= 0.0 or factor > 1.0:
                bad_cong += 1
                continue
            fmin = min(fmin, factor)
            fmax = max(fmax, factor)
        missing = len(expected - seen)
        if not congestion:
            print("时变拥挤度: 缺少 congestion.csv  FAIL（运行 tools/build_congestion.py）")
            all_ok = False
        elif bad_cong or missing:
            print("时变拥挤度: %d 行，格式/越界/缺失 %d  FAIL" % (len(congestion), bad_cong + missing))
            all_ok = False
        else:
            print("时变拥挤度: %d 行（%d 场景 × 3 × 96），factor %.3f~%.3f  PASS"
                  % (len(congestion), len(scenes), fmin, fmax))

        # F10–F14 日记数据体检
        uids = {u[0] for u in users if u}
        sids = {s[0] for s in scenes}
        bad_diary = 0
        missing_media = 0
        seen_ids = set()
        for row in diaries:
            if len(row) < 9:
                bad_diary += 1
                continue
            did, uid, sid = row[0].strip(), row[1].strip(), row[2].strip()
            title = row[3].strip()
            if not did or did in seen_ids or uid not in uids or sid not in sids or not title:
                bad_diary += 1
                continue
            seen_ids.add(did)
            try:
                heat = int(row[6])
                score_sum = int(row[7])
                score_cnt = int(row[8])
                tags = int(row[10]) if len(row) > 10 and row[10].strip() else 0
            except ValueError:
                bad_diary += 1
                continue
            if heat < 0 or score_cnt < 0 or score_sum < 0 or (score_cnt == 0 and score_sum != 0):
                bad_diary += 1
            if tags < 0 or tags > 255:
                bad_diary += 1
            if len(row) > 11 and row[11].strip():
                try:
                    import base64
                    base64.b64decode(row[11].strip(), validate=True)
                except Exception:
                    bad_diary += 1
            for rel in (row[5] if len(row) > 5 else "").split(";"):
                rel = rel.strip()
                if rel and not os.path.exists(os.path.join(base, rel)):
                    missing_media += 1
        if len(diaries) < 20:
            print("日记: %d 条（要求 ≥ 20）  FAIL（运行 tools/make_diaries.py）" % len(diaries))
            all_ok = False
        elif bad_diary or missing_media:
            print("日记: %d 条，格式/作者/目的地/标签/存档问题 %d，媒体缺失 %d  FAIL"
                  % (len(diaries), bad_diary, missing_media))
            all_ok = False
        else:
            print("日记: %d 条（作者/目的地/兴趣标签/媒体路径/comp 存档均合法）  PASS" % len(diaries))

    print("总体:", "PASS" if all_ok else "FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
