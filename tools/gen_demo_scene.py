# -*- coding: utf-8 -*-
"""生成演示用的两套场景数据（校园 + 景区）。

输出 data/ 下的 scenes.csv / nodes.csv / edges.csv / poi.csv / areas.csv，
格式与 include/store/DataStore.h 中的数据结构一一对应。

注意：这是“演示数据”，用于把 UI 与算法主干跑通；正式交付会换成
OSM 真实路网 + 210 个场景实例化（见计划书 4.5）。
"""
import csv
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data_demo")   # 合成数据只写到 data_demo，别覆盖真实 OSM 数据
os.makedirs(DATA, exist_ok=True)

rnd = random.Random(20261215)

# ---------------------------------------------------------------- 分类
# 1 景点 2 教学楼 3 办公楼 4 宿舍楼 5 食堂 6 超市 7 咖啡 8 洗手间 9 图书馆
# 10 运动场 11 校门 12 快递 13 停车点 14 医务室 15 打印店 16 游客服务 17 乘车点 18 码头
CAMPUS_BUILDINGS = [
    ("教一楼", 2), ("教二楼", 2), ("教三楼", 2), ("教四楼", 2), ("教五楼", 2),
    ("教六楼", 2), ("科研楼", 2), ("实验楼", 2), ("国际学院", 2), ("综合教学楼", 2),
    ("主楼", 3), ("行政楼", 3), ("档案馆", 3), ("学生活动中心", 3),
    ("学一宿舍楼", 4), ("学二宿舍楼", 4), ("学三宿舍楼", 4), ("学四宿舍楼", 4),
    ("学五宿舍楼", 4), ("学六宿舍楼", 4),
    ("图书馆", 9), ("校史馆", 1), ("体育馆", 10), ("游泳馆", 10),
]

CAMPUS_FACILITIES = (
    [("一食堂", 5), ("二食堂", 5), ("三食堂", 5), ("清真餐厅", 5), ("教工餐厅", 5), ("面馆", 5)]
    + [("便利蜂便利店", 6), ("京东便利店", 6), ("学生超市", 6), ("文具店", 6), ("水果店", 6),
       ("面包房", 6), ("理发店", 6), ("自助洗衣房", 6), ("快递超市", 6), ("自动售货机", 6)]
    + [("瑞幸咖啡", 7), ("蜜雪冰城", 7), ("库迪咖啡", 7), ("书吧咖啡", 7), ("图书馆咖啡", 7), ("咖啡角", 7)]
    + [(f"{i}号公共卫生间", 8) for i in range(1, 13)]
    + [("篮球场", 10), ("足球场", 10), ("网球场", 10), ("排球场", 10), ("健身区", 10)]
    + [("东门", 11), ("南门", 11), ("西门", 11), ("北门", 11)]
    + [("菜鸟驿站", 12), ("近邻宝快递柜", 12), ("顺丰驿站", 12), ("邮政服务点", 12),
       ("京东快递点", 12), ("德邦代收点", 12)]
    + [("东区停车场", 13), ("西区停车场", 13), ("自行车棚A", 13), ("自行车棚B", 13)]
    + [("校医院", 14), ("门诊部", 14)]
    + [("东区打印店", 15), ("西区打印店", 15), ("图书馆打印点", 15),
       ("教学楼打印点", 15), ("宿舍区打印点", 15)]
)

PARK_BUILDINGS = [
    ("佛香阁", 1), ("排云殿", 1), ("长廊", 1), ("十七孔桥", 1), ("石舫", 1), ("文昌阁", 1),
    ("铜牛", 1), ("玉澜堂", 1), ("乐寿堂", 1), ("仁寿殿", 1), ("听鹂馆", 1), ("谐趣园", 1),
    ("西堤", 1), ("南湖岛", 1), ("东宫门", 11), ("北宫门", 11), ("新建宫门", 11), ("智慧海", 1),
    ("宝云阁", 1), ("铜亭", 1), ("廓如亭", 1), ("万寿山", 1), ("苏州街", 1), ("昆明湖", 1),
]

PARK_FACILITIES = (
    [("游客中心", 16), ("咨询服务处", 16), ("行李寄存处", 16), ("母婴室", 16), ("失物招领处", 16),
     ("导游服务处", 16), ("讲解器租借处", 16), ("残疾人服务点", 16), ("医疗救助站", 14), ("休息驿站", 16)]
    + [("皇家园林商店", 6), ("文创商店", 6), ("纪念品商店", 6), ("便利店", 6), ("水果店", 6), ("古风茶铺", 6)]
    + [("湖畔咖啡", 7), ("山腰咖啡", 7), ("茶社", 7), ("甜品屋", 7)]
    + [("御膳房餐厅", 5), ("听鹂馆餐厅", 5), ("快餐亭", 5), ("湖鲜馆", 5), ("小吃街", 5), ("面馆", 5)]
    + [(f"{i}号公共卫生间", 8) for i in range(1, 13)]
    + [("东宫门停车场", 13), ("北宫门停车场", 13), ("南湖岛码头停车场", 13), ("大巴停车场", 13)]
    + [("电瓶车东站", 17), ("电瓶车西站", 17), ("电瓶车南站", 17), ("电瓶车北站", 17), ("电瓶车环湖站", 17)]
    + [("南湖岛码头", 18), ("石舫码头", 18), ("昆明湖游船码头", 18), ("苏州街码头", 18)]
)

# ---------------------------------------------------------------- 工具


def nearest_node(nodes, x, y):
    best, bd = nodes[0][0], 1e18
    for n in nodes:
        d = (n[2] - x) ** 2 + (n[3] - y) ** 2
        if d < bd:
            bd, best = d, n[0]
    return best


def rounded_rect(cx, cy, w, h, r=6.0, steps=3):
    """圆角矩形多边形（面积类用）。"""
    pts = []
    for ox, oy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90),
                       (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for k in range(steps + 1):
            a = math.radians(a0 + 90.0 * k / steps)
            pts.append((cx + ox + r * math.cos(a), cy + oy + r * math.sin(a)))
    return pts


def ellipse_poly(cx, cy, rx, ry, n=28):
    return [(cx + rx * math.cos(2 * math.pi * k / n),
             cy + ry * math.sin(2 * math.pi * k / n)) for k in range(n)]


def connected(edges, node_ids):
    adj = {i: [] for i in node_ids}
    for e in edges:
        adj[e[1]].append(e[2])
        adj[e[2]].append(e[1])
    seen, stack = {node_ids[0]}, [node_ids[0]]
    while stack:
        u = stack.pop()
        for v in adj[u]:
            if v not in seen:
                seen.add(v)
                stack.append(v)
    return len(seen) == len(node_ids)


# ---------------------------------------------------------------- 校园


def gen_campus(sid, rid):
    cols, rows = 9, 7
    xs = [-280 + i * 70 for i in range(cols)]
    ys = [-180 + j * 60 for j in range(rows)]

    nodes, idx = [], {}
    for j in range(rows):
        for i in range(cols):
            x = xs[i] + (rnd.uniform(-7, 7) if 0 < i < cols - 1 else 0)
            y = ys[j] + (rnd.uniform(-6, 6) if 0 < j < rows - 1 else 0)
            idx[(i, j)] = rid["node"]
            nodes.append([rid["node"], sid, round(x, 2), round(y, 2), 0])
            rid["node"] += 1
    pos = {n[0]: (n[2], n[3]) for n in nodes}

    def make(a, b, rtype, mask, v0, cong):
        L = round(math.hypot(pos[a][0] - pos[b][0], pos[a][1] - pos[b][1]), 1)
        for u, v in ((a, b), (b, a)):
            edges.append([sid, u, v, L, round(v0, 2), round(cong, 3), mask, rtype])

    edges = []
    for j in range(rows):
        for i in range(cols - 1):
            a, b = idx[(i, j)], idx[(i + 1, j)]
            perimeter = j in (0, rows - 1) or i in (0, cols - 2)
            main = j == rows // 2 or i in (2, 6)
            if perimeter:
                make(a, b, 1, 7, 1.30, rnd.uniform(0.60, 0.85))
            elif main:
                make(a, b, 1, 3, 1.35, rnd.uniform(0.55, 0.80))
            elif rnd.random() < 0.18:
                make(a, b, 2, 1, 0.90, rnd.uniform(0.75, 1.0))
            else:
                make(a, b, 0, 3, 1.20, rnd.uniform(0.75, 1.0))
    for i in range(cols):
        for j in range(rows - 1):
            a, b = idx[(i, j)], idx[(i, j + 1)]
            perimeter = i in (0, cols - 1) or j in (0, rows - 2)
            main = i in (2, 6) or j == rows // 2
            if perimeter:
                make(a, b, 1, 7, 1.30, rnd.uniform(0.60, 0.85))
            elif main:
                make(a, b, 1, 3, 1.35, rnd.uniform(0.55, 0.80))
            elif rnd.random() < 0.18:
                make(a, b, 2, 1, 0.90, rnd.uniform(0.75, 1.0))
            else:
                make(a, b, 0, 3, 1.20, rnd.uniform(0.75, 1.0))

    # 去掉少量次要边，制造断头路（保持连通）
    for _ in range(8):
        cand = [e for e in edges if e[7] == 0]
        if not cand:
            break
        e = rnd.choice(cand)
        trial = [x for x in edges if not ((x[1], x[2]) in ((e[1], e[2]), (e[2], e[1])))]
        if connected(trial, [n[0] for n in nodes]):
            edges = trial

    # 街区：4 个做绿地/水面/操场，24 个放建筑
    blocks = [(i, j) for i in range(cols - 1) for j in range(rows - 1)]
    rnd.shuffle(blocks)
    area_blocks, bld_blocks = blocks[:4], blocks[4:28]

    def bc(i, j):
        return ((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2)

    areas = []
    kinds = [1, 1, 2, 3]
    for (i, j), k in zip(area_blocks, kinds):
        cx, cy = bc(i, j)
        if k == 1:
            pts = rounded_rect(cx, cy, 52, 40, 8)
        elif k == 2:
            pts = ellipse_poly(cx, cy, 25, 17)
        else:
            pts = rounded_rect(cx, cy, 54, 42, 6)
        areas.append([sid, k] + [round(v, 1) for p in pts for v in p])

    buildings = []
    for (i, j), (name, cat) in zip(bld_blocks, CAMPUS_BUILDINGS):
        cx, cy = bc(i, j)
        cx += rnd.uniform(-4, 4)
        cy += rnd.uniform(-3, 3)
        w, h = rnd.choice([30, 34, 38, 42]), rnd.choice([16, 18, 20, 22])
        buildings.append((name, cat, cx, cy, w, h))

    used = [(b[2], b[3], b[4] + 4, b[5] + 4) for b in buildings]
    pois = []
    for name, cat, cx, cy, w, h in buildings:
        pois.append([rid["poi"], sid, name, cat, round(cx, 1), round(cy, 1),
                     rnd.randint(1800, 24000), round(rnd.uniform(4.1, 4.9), 1),
                     rnd.randint(1, 15), nearest_node(nodes, cx, cy), w, h])
        rid["poi"] += 1

    fillers = []
    for (i, j) in blocks[28:]:
        if rnd.random() < 0.85:
            cx, cy = bc(i, j)
            fw, fh = rnd.choice([38, 44, 50]), rnd.choice([24, 28, 32])
            fillers.append([sid, 4] + [round(v, 1) for p in rounded_rect(cx, cy, fw, fh, 3) for v in p])
    areas.extend(fillers)

    pool = [n for n in nodes if abs(n[2]) <= 245 and abs(n[3]) <= 150]
    for name, cat in CAMPUS_FACILITIES:
        for _ in range(12):
            n = rnd.choice(pool)
            ang, r = rnd.uniform(0, 2 * math.pi), rnd.uniform(8, 18)
            x = max(-260, min(260, n[2] + r * math.cos(ang)))
            y = max(-170, min(170, n[3] + r * math.sin(ang)))
            if not any(abs(x - bx) < bw / 2 and abs(y - by) < bh / 2 for bx, by, bw, bh in used):
                break
        pois.append([rid["poi"], sid, name, cat, round(x, 1), round(y, 1),
                     rnd.randint(600, 18000), round(rnd.uniform(3.9, 4.9), 1),
                     rnd.randint(1, 15), n[0], 0, 0])
        rid["poi"] += 1

    lib = [p for p in pois if p[3] == 9]
    start = nearest_node(nodes, 0, 80)   # “我的位置”放在校园中南部，避免被左上角卡片挡住
    meta = [sid, "北邮西土城校区", "校园", start, 9812, 4.7]
    return meta, nodes, edges, pois, areas


# ---------------------------------------------------------------- 景区


def gen_park(sid, rid):
    ry = 0.72
    rings = [(150, 18), (210, 20), (270, 22)]
    nodes, ring_ids = [], []
    for r, n in rings:
        ids = []
        for k in range(n):
            a = 2 * math.pi * k / n
            x = r * math.cos(a) + rnd.uniform(-4, 4)
            y = r * ry * math.sin(a) + rnd.uniform(-3, 3)
            ids.append(rid["node"])
            nodes.append([rid["node"], sid, round(x, 2), round(y, 2), 0])
            rid["node"] += 1
        ring_ids.append(ids)
    pos = {n[0]: (n[2], n[3]) for n in nodes}

    def make(a, b, rtype=0, mask=3, v0=1.2, cong=None):
        L = round(math.hypot(pos[a][0] - pos[b][0], pos[a][1] - pos[b][1]), 1)
        c = cong if cong is not None else rnd.uniform(0.7, 1.0)
        for u, v in ((a, b), (b, a)):
            edges.append([sid, u, v, L, round(v0, 2), round(c, 3), mask, rtype])

    edges = []
    for ri, ids in enumerate(ring_ids):
        for k in range(len(ids)):
            a, b = ids[k], ids[(k + 1) % len(ids)]
            if ri == 2:
                make(a, b, 1, 7, 1.30, rnd.uniform(0.6, 0.85))
            else:
                make(a, b, 0, 3, 1.20)
    for ri in range(2):
        for a in ring_ids[ri]:
            b = min(ring_ids[ri + 1], key=lambda n: (pos[n][0] - pos[a][0]) ** 2 + (pos[n][1] - pos[a][1]) ** 2)
            make(a, b, 0, 3, 1.20)
    # 两座桥，横跨湖面
    for ids, k in ((ring_ids[0], 0), (ring_ids[1], 0)):
        make(ids[k], ids[k + len(ids) // 2], 1, 3, 1.25, 0.9)

    # 外圈尽端支路
    outer = ring_ids[2]
    for k in range(0, len(outer), 3):
        a = outer[k]
        ang = math.atan2(pos[a][1], pos[a][0])
        prev = a
        for step in (1, 2):
            x = pos[a][0] + (37 * step) * math.cos(ang)
            y = pos[a][1] + (37 * step) * math.sin(ang) / ry
            nid = rid["node"]
            nodes.append([nid, sid, round(x, 2), round(y, 2), 0])
            rid["node"] += 1
            pos[nid] = (round(x, 2), round(y, 2))
            make(prev, nid, 0, 1, 0.95)
            prev = nid

    areas = [[sid, 2] + [round(v, 1) for p in ellipse_poly(0, 0, 120, 86) for v in p]]
    for ang_deg in (40, 130, 235):
        a = math.radians(ang_deg)
        cx, cy = 300 * math.cos(a), 300 * 0.72 * math.sin(a)
        pts = rounded_rect(cx, cy, 46, 34, 7)
        areas.append([sid, 1] + [round(v, 1) for p in pts for v in p])
    # 环间绿地，避免地图太空
    for ang_deg in (70, 110, 170, 215, 280, 320):
        a = math.radians(ang_deg)
        cx, cy = 240 * math.cos(a), 240 * 0.72 * math.sin(a)
        pts = rounded_rect(cx, cy, 40, 28, 7)
        areas.append([sid, 1] + [round(v, 1) for p in pts for v in p])

    buildings, pois = [], []
    for k, (name, cat) in enumerate(PARK_BUILDINGS):
        a = 2 * math.pi * (k + 0.5) / len(PARK_BUILDINGS)
        cx, cy = 320 * math.cos(a), 320 * 0.74 * math.sin(a)
        w, h = 44, 22
        buildings.append((name, cat, cx, cy, w, h))
    used = [(b[2], b[3], b[4] + 4, b[5] + 4) for b in buildings]
    for name, cat, cx, cy, w, h in buildings:
        pois.append([rid["poi"], sid, name, cat, round(cx, 1), round(cy, 1),
                     rnd.randint(1200, 40000), round(rnd.uniform(4.0, 4.9), 1),
                     rnd.randint(1, 15), nearest_node(nodes, cx, cy), w, h])
        rid["poi"] += 1
    pool = [n for n in nodes if math.hypot(n[2], n[3] / 0.74) <= 300]
    for name, cat in PARK_FACILITIES:
        for _ in range(12):
            n = rnd.choice(pool)
            ang, r = rnd.uniform(0, 2 * math.pi), rnd.uniform(8, 18)
            x, y = n[2] + r * math.cos(ang), n[3] + r * math.sin(ang)
            d = math.hypot(x, y / 0.74)
            if d > 430:
                x, y = x * 430 / d, (y / 0.74) * 430 / d * 0.74
            if not any(abs(x - bx) < bw / 2 and abs(y - by) < bh / 2 for bx, by, bw, bh in used):
                break
        pois.append([rid["poi"], sid, name, cat, round(x, 1), round(y, 1),
                     rnd.randint(600, 26000), round(rnd.uniform(3.9, 4.9), 1),
                     rnd.randint(1, 15), n[0], 0, 0])
        rid["poi"] += 1

    gate = [p for p in pois if p[2] == "东宫门"]
    start = nearest_node(nodes, 0, 150)   # 景区：南侧入口附近
    meta = [sid, "颐和园", "景区", start, 25400, 4.6]
    return meta, nodes, edges, pois, areas


# ---------------------------------------------------------------- 预览


def preview(meta, nodes, edges, pois, areas, path, title):
    from PIL import Image, ImageDraw, ImageFont
    W, H = 1200, 760
    img = Image.new("RGB", (W, H), (244, 246, 249))
    d = ImageDraw.Draw(img)
    xs = [n[2] for n in nodes]; ys = [n[3] for n in nodes]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    span = max(max(xs) - min(xs), (max(ys) - min(ys)) * W / H) * 1.15
    s = W / span

    def tp(x, y):
        return ((x - cx) * s + W / 2, (y - cy) * s + H / 2)

    pos = {n[0]: (n[2], n[3]) for n in nodes}
    for a in areas:
        pts = [tp(a[2 + i], a[3 + i]) for i in range(0, len(a) - 2, 2)]
        col = {1: (221, 238, 218), 2: (207, 227, 247), 3: (227, 234, 247),
               4: (232, 236, 243)}.get(a[1], (230, 230, 230))
        d.polygon(pts, fill=col)
    for e in edges:
        if e[1] < e[2]:
            d.line([tp(*pos[e[1]]), tp(*pos[e[2]])], fill=(255, 255, 255), width=max(2, int(7 * s)))
    for p in pois:
        if p[10] > 0:
            x, y = tp(p[4], p[5])
            w, h = p[10] * s, p[11] * s
            d.rounded_rectangle([x - w / 2, y - h / 2, x + w / 2, y + h / 2], radius=4,
                                fill=(233, 237, 244), outline=(215, 222, 234))
    for p in pois:
        if p[10] == 0:
            x, y = tp(p[4], p[5])
            d.ellipse([x - 4, y - 4, x + 4, y + 4], fill=(22, 119, 255), outline=(255, 255, 255))
    try:
        f = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 15)
    except Exception:
        f = None
    d.text((24, 18), title, font=f, fill=(29, 33, 41))
    img.save(path)
    return path


def main():
    rid = {"node": 1, "poi": 1}
    all_data = []
    for sid, gen in ((1, gen_campus), (2, gen_park)):
        all_data.append(gen(sid, rid))

    def dump(name, header, rows):
        with open(os.path.join(DATA, name), "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(header)
            w.writerows(rows)

    dump("scenes.csv", ["id", "name", "type", "startNode", "heat", "rating"],
         [d[0] for d in all_data])
    dump("nodes.csv", ["id", "sceneId", "x", "y", "kind"], [n for d in all_data for n in d[1]])
    dump("edges.csv", ["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"],
         [e for d in all_data for e in d[2]])
    dump("poi.csv", ["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags",
                     "nodeId", "w", "h"], [p for d in all_data for p in d[3]])
    # areas 是变长列，单独写
    with open(os.path.join(DATA, "areas.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["sceneId", "kind", "x1", "y1", "x2", "y2", "..."])
        for d in all_data:
            for a in d[4]:
                w.writerow(a)

    for d in all_data:
        meta, nodes, edges, pois, areas = d
        print(f"scene {meta[0]} {meta[1]}: nodes={len(nodes)} edges={len(edges)} "
              f"pois={len(pois)} areas={len(areas)} startNode={meta[3]}")
    for d in all_data:
        preview(*d, os.path.join(DATA, f"preview_scene{d[0][0]}.png"), d[0][1])


if __name__ == "__main__":
    main()
