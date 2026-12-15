# -*- coding: utf-8 -*-
"""从 OpenStreetMap（Overpass API）抓取真实“模板”场景，转换成 CSV。

模板（7 套）：
  1. 北京邮电大学（西土城校区）  2. 颐和园  3. 圆明园遗址公园
  4. 天坛公园  5. 清华大学  6. 奥林匹克森林公园  7. 北海公园

输出（覆盖 data_templates/ 下同名文件）：
  scenes.csv  nodes.csv  edges.csv  poi.csv  areas.csv  footprints.csv

注意：本脚本只负责生成“模板”（data_templates/），不再直接生成 data/。
210 个场景由 tools/build_scenes.py 用模板 + tools/scenes_meta_*.csv 实例化到 data/。

数据版权：© OpenStreetMap contributors, ODbL 1.0
"""
import csv
import json
import math
import os
import random
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data_templates")
CACHE = os.path.join(HERE, "_cache")
os.makedirs(DATA, exist_ok=True)
os.makedirs(CACHE, exist_ok=True)

UA = "DSH-TravelCourseProject/0.1 (BUPT data-structures homework)"
EPS = [
    "https://overpass.kumi.systems/api/interpreter",
    "https://overpass.private.coffee/api/interpreter",
    "https://overpass-api.de/api/interpreter",
    "https://overpass.openstreetmap.fr/api/interpreter",
]

# 场景定义：bbox = (south, west, north, east)
SCENES = [
    dict(id=1, name="北邮西土城校区", type="校园",
         bbox=(39.9553, 116.3475, 39.9650, 116.3565),
         # 南门（relation 2178713 的中心）
         start=(39.9565981, 116.3524381),
         # 初始视野：北京邮电大学（西土城校区）way 279303636 的 bbox
         view=(39.9568086, 116.348867, 39.9636959, 116.3549669),
         heat=9812, rating=4.7),
    dict(id=2, name="颐和园", type="景区",
         bbox=(39.9790, 116.2545, 40.0013, 116.2773),
         # 新建宫门内侧（门内步道上）：门外节点与园内步道在 OSM 里并不直连
         start=(39.98930, 116.27490),
         # 初始视野：颐和园 way 29228773 的 bbox
         view=(39.9792274, 116.2547821, 40.0011293, 116.2770684),
         heat=25400, rating=4.6),
    dict(id=3, name="圆明园", type="景区",
         # bbox 略大于园区；园区边界：way 24827108（圆明园遗址公园）
         bbox=(39.9950, 116.2800, 40.0150, 116.3145),
         start=(40.0051, 116.2972),
         view=(39.99654, 116.28164, 40.01362, 116.31267),
         heat=18300, rating=4.7),
    dict(id=4, name="天坛公园", type="景区",
         # 园区边界：way 24824550
         bbox=(39.8715, 116.3925, 39.8885, 116.4160),
         start=(39.8799, 116.4042),
         view=(39.87296, 116.39415, 39.88683, 116.41422),
         heat=19200, rating=4.8),
    dict(id=5, name="清华大学", type="校园",
         # 校园边界：relation 7469216（amenity=university）
         bbox=(39.9900, 116.3075, 40.0135, 116.3330),
         start=(40.0016, 116.3200),
         view=(39.99133, 116.30926, 40.01195, 116.33082),
         heat=10900, rating=4.8),
    dict(id=6, name="奥林匹克森林公园", type="景区",
         # 园区边界：way 33616744
         bbox=(40.0070, 116.3655, 40.0345, 116.4055),
         start=(40.0208, 116.3855),
         view=(40.00825, 116.36724, 40.03327, 116.40378),
         heat=17800, rating=4.7),
    dict(id=7, name="北海公园", type="景区",
         # 园区边界：way 366464114
         bbox=(39.9195, 116.3765, 39.9335, 116.3885),
         start=(39.9265, 116.3825),
         view=(39.92106, 116.37812, 39.93191, 116.38688),
         heat=15600, rating=4.6),
]


def overpass(query, timeout=240, tries=10):
    body = urllib.parse.urlencode({"data": query}).encode()
    last = None
    for attempt in range(tries):
        for ep in EPS:
            try:
                req = urllib.request.Request(ep, data=body, headers={"User-Agent": UA})
                with urllib.request.urlopen(req, timeout=timeout) as r:
                    raw = r.read().decode("utf-8")
                if raw.lstrip().startswith("{"):
                    return json.loads(raw)
                last = RuntimeError(raw[:300])
            except Exception as e:  # noqa: BLE001
                last = e
            time.sleep(1.2)
        print("   overpass 重试，等待 5s ...", flush=True)
        time.sleep(5)
    raise last


def fetch_scene(sc, path):
    s, w, n, e = sc["bbox"]
    bbox = f"{s},{w},{n},{e}"
    q = f"""[out:json][timeout:240];
(
  way["highway"]({bbox});
  node["highway"~"traffic_signals|crossing|bus_stop|elevator"]({bbox});
  way["building"]({bbox});
  relation["building"]({bbox});
  way["amenity"]({bbox});
  relation["amenity"]({bbox});
  node["amenity"]({bbox});
  way["shop"]({bbox});
  node["shop"]({bbox});
  way["tourism"]({bbox});
  relation["tourism"]({bbox});
  node["tourism"]({bbox});
  way["leisure"]({bbox});
  relation["leisure"]({bbox});
  node["leisure"]({bbox});
  way["natural"]({bbox});
  relation["natural"]({bbox});
  way["landuse"]({bbox});
  relation["landuse"]({bbox});
  way["waterway"]({bbox});
  relation["waterway"]({bbox});
  way["office"]({bbox});
  node["office"]({bbox});
  node["barrier"~"gate|entrance"]({bbox});
  node["entrance"]({bbox});
);
out geom;"""
    if os.path.exists(path) and os.path.getsize(path) > 1000:
        print(f"   使用缓存 {os.path.basename(path)}", flush=True)
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    print(f"   请求 Overpass：{sc['name']} {bbox} ...", flush=True)
    d = overpass(q)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(d, f, ensure_ascii=False)
    print(f"   已缓存：{os.path.getsize(path)//1024} KB", flush=True)
    return d


# ---------------------------------------------------------------- 分类


def classify(tags, name):
    """返回 1..20 的类别号；0 表示不作为 POI（只当普通地图要素）。"""
    a = tags.get("amenity", "")
    s = tags.get("shop", "")
    t = tags.get("tourism", "")
    l = tags.get("leisure", "")
    b = tags.get("building", "")
    o = tags.get("office", "")
    hw = tags.get("highway", "")
    nm = name or ""

    # 明确标签优先
    if a == "university":
        return 2
    if a in ("college", "school", "kindergarten"):
        return 2
    if a == "library":
        return 9
    if a == "cafe":
        return 7
    if a in ("restaurant", "fast_food", "food_court", "canteen"):
        return 5
    if a == "toilets":
        return 8
    if a in ("hospital", "clinic", "doctors"):
        return 14
    if a in ("parking", "parking_entrance"):
        return 13
    if a in ("bus_station",):
        return 17
    if a in ("bank", "atm"):
        return 19
    if a in ("hospital",):
        return 14
    if a == "fuel":
        return 21
    if a == "post_office":
        return 22
    if a == "veterinary":
        return 14
    if a == "dormitory":
        return 4
    if a == "townhall":
        return 3
    if a in ("police", "fire_station"):
        return 3
    if a == "marketplace":
        return 6
    if a == "pharmacy":
        return 14
    if a in ("bench", "bicycle_parking", "drinking_water", "waste_basket"):
        return 0

    if t in ("attraction", "museum", "viewpoint", "artwork", "gallery", "theme_park"):
        return 1
    if t == "information":
        return 16
    if t in ("hotel", "guest_house", "hostel", "motel"):
        return 20

    if a == "vending_machine":
        return 6
    if s == "ticket":
        return 16
    if tags.get("public_transport") == "station":
        return 17
    if s:
        return 6
    if o:
        return 3
    if l in ("sports_centre", "fitness_centre", "stadium"):
        return 10
    if l in ("pitch", "track"):
        return 10
    if l in ("park", "garden", "playground", "nature_reserve"):
        return 0  # 绿地/公园作为面域，不单独生成点
    if hw == "bus_stop":
        return 17

    # 名称关键词兜底
    if any(k in nm for k in ("食堂", "餐厅", "饭馆")):
        return 5
    if any(k in nm for k in ("咖啡", "奶茶", "茶社", "茶室")):
        return 7
    if any(k in nm for k in ("卫生间", "洗手间", "厕所")):
        return 8
    if "图书馆" in nm:
        return 9
    if any(k in nm for k in ("宿舍", "公寓")):
        return 4
    if any(k in nm for k in ("医院", "医务", "门诊")):
        return 14
    if any(k in nm for k in ("超市", "便利店", "商店", "小卖部")):
        return 6
    if any(k in nm for k in ("银行", "ATM")):
        return 19
    if any(k in nm for k in ("宾馆", "酒店")):
        return 20
    if "停车场" in nm:
        return 13
    if "码头" in nm:
        return 18
    if "电瓶车" in nm or "车站" in nm:
        return 17
    if "游客" in nm or "售票" in nm:
        return 16
    if "快递" in nm or "驿站" in nm:
        return 12
    if "打印" in nm:
        return 15
    if nm.endswith("门") and ("宫门" in nm or "校门" in nm or "大门" in nm or "南门" in nm or "北门" in nm or "东门" in nm or "西门" in nm):
        return 11
    if b in ("school", "university", "college", "kindergarten"):
        return 2
    if b in ("dormitory",):
        return 4
    if b in ("office", "commercial"):
        return 3
    return 0


# 桥 / 亭 / 阁 / 殿 / 塔 等景区建筑
PARK_WORDS = ("桥", "亭", "阁", "殿", "塔", "宫", "堂", "馆", "楼", "祠", "庙", "门", "堤", "岛", "湖", "山", "园", "轩", "廊", "舫", "阁")
CAMPUS_WORDS = ("楼", "馆", "厅", "中心", "学院", "所")

# 无名但属于服务设施的点：生成通用名（如“公共卫生间”），避免丢掉 OSM 里大量没有 name 的设施
UNNAMED_NODE_POI = {
    ("amenity", "toilets"): (8, "公共卫生间"),
    ("amenity", "fast_food"): (5, "餐饮点"),
    ("amenity", "restaurant"): (5, "餐厅"),
    ("amenity", "cafe"): (7, "咖啡点"),
    ("amenity", "vending_machine"): (6, "自动售货机"),
    ("amenity", "bus_station"): (17, "公交站"),
    ("amenity", "parking"): (13, "停车场"),
    ("amenity", "parking_entrance"): (13, "停车场入口"),
    ("tourism", "information"): (16, "游客服务点"),
    ("public_transport", "station"): (17, "乘车点"),
    ("shop", "kiosk"): (6, "小卖部"),
    ("shop", "gift"): (6, "礼品店"),
    ("shop", "ticket"): (16, "售票点"),
    ("shop", "books"): (6, "书店"),
}


def is_named_building(tags, name, scene_type):
    if not name:
        return False
    cat = classify(tags, name)
    if cat > 0:
        return True
    if scene_type == "景区" and any(w in name for w in PARK_WORDS):
        return True
    if scene_type == "校园" and any(w in name for w in CAMPUS_WORDS):
        return True
    return False


def building_cat(tags, name, scene_type):
    cat = classify(tags, name)
    if cat > 0:
        return cat
    if scene_type == "景区":
        return 1
    return 3


# ---------------------------------------------------------------- 几何


def project(lat, lon, lat0, lon0):
    x = (lon - lon0) * math.cos(math.radians(lat0)) * 111320.0
    y = -(lat - lat0) * 110540.0
    return round(x, 1), round(y, 1)


def ring_centroid(pts):
    if not pts:
        return 0.0, 0.0
    return sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)


def ring_area(pts):
    a = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        a += x1 * y2 - x2 * y1
    return abs(a) / 2.0


def simplify(pts, tol):
    """Douglas-Peucker 简化（tol 单位米），减少路网节点数。"""
    if len(pts) < 4:
        return pts
    # 保留首尾，迭代版
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        i0, i1 = stack.pop()
        if i1 <= i0 + 1:
            continue
        x0, y0 = pts[i0]
        x1, y1 = pts[i1]
        dx, dy = x1 - x0, y1 - y0
        norm = math.hypot(dx, dy) or 1e-9
        best, bi = 0.0, -1
        for k in range(i0 + 1, i1):
            x, y = pts[k]
            d = abs(dx * (y0 - y) - (x0 - x) * dy) / norm
            if d > best:
                best, bi = d, k
        if best > tol:
            keep[bi] = True
            stack.append((i0, bi))
            stack.append((bi, i1))
    return [p for p, k in zip(pts, keep) if k]


# ---------------------------------------------------------------- 主流程


# ---------------------------------------------------------------- 兴趣标签（8 位）
# 与 C++ 侧 ds::interestName / ds::interestMaskFromText 保持一致：
# bit0 历史人文 / bit1 自然风光 / bit2 美食 / bit3 购物 /
# bit4 休闲娱乐 / bit5 运动健身 / bit6 校园学习 / bit7 摄影打卡
INTEREST_HISTORY = 1 << 0
INTEREST_NATURE = 1 << 1
INTEREST_FOOD = 1 << 2
INTEREST_SHOPPING = 1 << 3
INTEREST_LEISURE = 1 << 4
INTEREST_SPORT = 1 << 5
INTEREST_CAMPUS = 1 << 6
INTEREST_PHOTO = 1 << 7

HISTORY_WORDS = ("宫", "殿", "寺", "庙", "塔", "阁", "亭", "祠", "陵", "遗址", "城墙",
                 "故居", "博物馆", "纪念馆", "校史", "纪念", "碑", "像", "雕像", "塑像",
                 "堂", "庵", "坛", "城", "旧址", "桥", "廊", "门")
NATURE_WORDS = ("湖", "山", "林", "园", "草", "花", "海", "岛", "河", "溪", "瀑", "湿",
                "树", "荷", "梅", "柳", "竹", "谷", "峰", "泉", "池", "潭", "堤")


def interest_mask(cat, name, scene_type):
    """按类别 + 名称关键词给 POI 打 8 位兴趣标签；无法归类的纯服务设施返回 0。"""
    b = 0

    def has(words):
        return any(w in name for w in words)

    if cat == 1:  # 景点
        b |= INTEREST_PHOTO
        if scene_type == "校园":
            b |= INTEREST_CAMPUS
        if has(HISTORY_WORDS):
            b |= INTEREST_HISTORY
        if has(NATURE_WORDS):
            b |= INTEREST_NATURE
        if scene_type != "校园" and not (b & (INTEREST_HISTORY | INTEREST_NATURE)):
            b |= INTEREST_HISTORY  # 无法从名字判断时，景区景点默认偏人文
    elif cat in (2, 9):  # 教学楼 / 图书馆
        b |= INTEREST_CAMPUS
    elif cat in (5, 7):  # 食堂 / 咖啡馆
        b |= INTEREST_FOOD
    elif cat == 6:  # 超市商店
        b |= INTEREST_SHOPPING
    elif cat == 10:  # 运动场
        b |= INTEREST_SPORT
    elif cat in (16, 18, 20):  # 游客服务 / 码头 / 住宿
        b |= INTEREST_LEISURE
        if cat == 18:
            b |= INTEREST_NATURE
    return b


def build(sc, rid):
    sid = sc["id"]
    path = os.path.join(CACHE, f"scene{sid}.json")
    d = fetch_scene(sc, path)
    lat0 = (sc["bbox"][0] + sc["bbox"][2]) / 2
    lon0 = (sc["bbox"][1] + sc["bbox"][3]) / 2

    nodes = []        # [id, sceneId, x, y, kind]
    edges = []        # [sceneId, from, to, len, v0, cong, vehMask, roadType]
    pois = []         # [id, sceneId, name, cat, x, y, heat, rating, tags, nodeId, w, h]
    areas = []        # [sceneId, kind, x1, y1, ...]
    footprints = []   # [poiId, x1, y1, ...]

    rnd = random.Random(1000 + sid)
    osm_to_local = {}
    node_xy = {}

    def local_node(osm_id, lat, lon, kind=0):
        if osm_id in osm_to_local:
            return osm_to_local[osm_id]
        rid["node"] += 1
        nid = rid["node"]
        x, y = project(lat, lon, lat0, lon0)
        nodes.append([nid, sid, x, y, kind])
        node_xy[nid] = (x, y)
        osm_to_local[osm_id] = nid
        return nid

    # 路网
    ROAD_MAIN = {"motorway", "trunk", "primary", "secondary", "tertiary", "unclassified",
                 "residential", "living_street", "service", "pedestrian", "road", "track"}
    ROAD_FOOT = {"footway", "path", "cycleway", "bridleway"}
    ROAD_STEP = {"steps"}

    # 统计被多条 highway 共享的 OSM 节点（交叉口），简化时必须保留
    use_count = {}
    for el in d["elements"]:
        if el["type"] != "way" or "highway" not in el.get("tags", {}):
            continue
        for oid in set(el.get("nodes") or []):
            use_count[oid] = use_count.get(oid, 0) + 1
    shared = {k for k, v in use_count.items() if v >= 2}

    way_count = 0
    for el in d["elements"]:
        if el["type"] != "way" or "highway" not in el.get("tags", {}):
            continue
        tags = el.get("tags", {})
        hw = tags.get("highway", "")
        geom = el.get("geometry") or []
        ids = el.get("nodes") or []
        if len(geom) < 2 or len(ids) != len(geom):
            continue
        if hw in ROAD_STEP:
            rtype, v0, mask = 2, 0.7, 1
        elif hw in ROAD_FOOT:
            rtype, v0, mask = 0, 1.15, 1
        elif hw in ROAD_MAIN:
            rtype, v0, mask = 1, 1.30, 7   # 步行 + 自行车 + 电瓶车
        else:
            continue

        oneway = tags.get("oneway", "")
        rev = oneway == "-1"
        single = oneway in ("yes", "true", "1", "-1")

        # 不简化：真实数据量不大（校园 ~1100 节点、颐和园 ~3000 节点），
        # 保留全部顶点可以避免“起点/POI 落在被删掉的步道顶点附近”造成的假断连。
        pts = [project(g["lat"], g["lon"], lat0, lon0) for g in geom]
        keep_idx = list(range(len(geom)))

        prev = None
        for k in keep_idx:
            nid = local_node(ids[k], geom[k]["lat"], geom[k]["lon"], 0)
            if prev is not None and nid != prev:
                x1, y1 = node_xy[prev]
                x2, y2 = node_xy[nid]
                L = round(math.hypot(x2 - x1, y2 - y1), 1)
                if L > 0.3:
                    cong = round(rnd.uniform(0.70, 0.95), 3)
                    if single:
                        if rev:
                            edges.append([sid, nid, prev, L, v0, cong, mask, rtype])
                        else:
                            edges.append([sid, prev, nid, L, v0, cong, mask, rtype])
                    else:
                        edges.append([sid, prev, nid, L, v0, cong, mask, rtype])
                        edges.append([sid, nid, prev, L, v0, cong, mask, rtype])
            prev = nid
        way_count += 1
    print(f"   路网 way {way_count} 条，节点 {len(nodes)}，有向边 {len(edges)}", flush=True)

    # 建筑（含 relation 的多边形）
    def polygons_of(el):
        if el["type"] == "way":
            g = el.get("geometry") or []
            if len(g) >= 4:
                return [[project(p["lat"], p["lon"], lat0, lon0) for p in g]]
            return []
        if el["type"] == "relation":
            out = []
            for m in el.get("members", []):
                if m.get("type") == "way" and m.get("role") in ("outer", "", "inner"):
                    g = m.get("geometry") or []
                    if len(g) >= 4:
                        pts = [project(p["lat"], p["lon"], lat0, lon0) for p in g]
                        if ring_area(pts) > 30:
                            out.append(pts)
            return out
        return []

    def nearest_node(x, y):
        if not nodes:
            return -1
        # 网格加速太小题大做；直接线性找，数据量在几千节点内
        best, bd = -1, 1e18
        for nd in nodes:
            if nd[1] != sid:
                continue
            d2 = (nd[2] - x) ** 2 + (nd[3] - y) ** 2
            if d2 < bd:
                bd, best = d2, nd[0]
        return best

    def add_poi(name, cat, x, y, node_id, w=0.0, h=0.0):
        rid["poi"] += 1
        pid = rid["poi"]
        heat = rnd.randint(200, 30000)
        rating = round(rnd.uniform(4.0, 4.9), 1)
        rnd.randint(1, 15)  # 旧版随机 tags；保留这次抽取，避免改动既有热度/评分序列
        pois.append([pid, sid, name, cat, round(x, 1), round(y, 1),
                     heat, rating, interest_mask(cat, name, sc["type"]), node_id, w, h])
        return pid

    # buildings（有名字的变 POI + footprint；没名字的成普通楼宇面域）
    building_count = 0
    for el in d["elements"]:
        if el["type"] not in ("way", "relation"):
            continue
        tags = el.get("tags", {})
        if "building" not in tags:
            continue
        polys = polygons_of(el)
        if not polys:
            continue
        # 取面积最大的环
        poly = max(polys, key=ring_area)
        if ring_area(poly) < 20:
            continue
        bname = tags.get("name", "")
        cat = building_cat(tags, bname, sc["type"]) if bname else 0
        named = is_named_building(tags, bname, sc["type"])
        cx, cy = ring_centroid(poly)
        nid = nearest_node(cx, cy)

        if named and bname:
            pid = add_poi(bname, cat, cx, cy, nid)
            footprints.append([pid] + [v for p in poly for v in p])
            building_count += 1
        else:
            # 普通楼宇：kind 4 面域
            areas.append([sid, 4] + [v for p in poly for v in p])

    print(f"   具名建筑 {building_count}", flush=True)

    # 面域：水 / 绿地 / 运动场 / 园区 / 步行广场
    def add_area(kind, poly):
        if ring_area(poly) < 50:
            return
        areas.append([sid, kind] + [v for p in poly for v in p])

    for el in d["elements"]:
        if el["type"] not in ("way", "relation"):
            continue
        tags = el.get("tags", {})
        if "building" in tags:
            continue
        polys = polygons_of(el)
        if not polys:
            continue
        nat = tags.get("natural", "")
        lu = tags.get("landuse", "")
        lei = tags.get("leisure", "")
        ww = tags.get("waterway", "")
        hw = tags.get("highway", "")
        amen = tags.get("amenity", "")

        kind = None
        if nat == "water" or ww == "riverbank" or lu in ("reservoir", "basin"):
            kind = 2
        elif lei in ("park", "garden", "nature_reserve") or nat in ("wood", "grassland", "scrub") \
                or lu in ("forest", "grass", "meadow", "recreation_ground", "village_green"):
            kind = 1
        elif lei in ("pitch", "playground", "track"):
            kind = 3
        elif amen == "university" or lu == "education":
            kind = 5
        elif hw == "pedestrian":
            kind = 6

        if kind is None:
            continue
        for poly in polys:
            add_area(kind, poly)

    # 点状服务设施（node + 具名 way）；无名服务点也收进来，生成通用名
    def unnamed_rule(tags):
        for (k, v), (cat, base) in UNNAMED_NODE_POI.items():
            if tags.get(k) == v:
                return cat, base
        return None

    def unique_poi_name(base):
        names = {p[2] for p in pois}
        if base not in names:
            return base
        k = 2
        while ("%s%d" % (base, k)) in names:
            k += 1
        return "%s%d" % (base, k)

    poi_seen = set()
    for el in d["elements"]:
        tags = el.get("tags", {})
        name = tags.get("name", "")
        if el["type"] == "node":
            if not name:
                rule = unnamed_rule(tags)
                if rule is None:
                    continue
                cat, base = rule
                lat, lon = el["lat"], el["lon"]
                x, y = project(lat, lon, lat0, lon0)
                add_poi(unique_poi_name(base), cat, x, y, nearest_node(x, y))
                continue
            cat = classify(tags, name)
            if cat == 0:
                continue
            lat, lon = el["lat"], el["lon"]
            x, y = project(lat, lon, lat0, lon0)
            if any(p[2] == name and abs(p[4] - x) < 5 and abs(p[5] - y) < 5 for p in pois):
                continue
            add_poi(name, cat, x, y, nearest_node(x, y))
            poi_seen.add((name, x, y))
        elif el["type"] == "way":
            if not name:
                continue
            if "building" in tags and name:
                # 建筑已经加过 POI，跳过
                continue
            cat = classify(tags, name)
            if cat == 0:
                continue
            polys = polygons_of(el)
            if not polys:
                continue
            poly = max(polys, key=ring_area)
            cx, cy = ring_centroid(poly)
            if any(p[2] == name and abs(p[4] - cx) < 5 and abs(p[5] - cy) < 5 for p in pois):
                continue
            add_poi(name, cat, cx, cy, nearest_node(cx, cy))

    # 起终点
    sx, sy = project(sc["start"][0], sc["start"][1], lat0, lon0)
    start_nid = nearest_node(sx, sy)

    # 同名且相距 60m 内的重复 POI 去重（OSM 里同一设施常同时有 node 和 way）
    kept = []
    fp_ids = {f[0] for f in footprints}
    for p in pois:
        dup = None
        for q in kept:
            if q[2] == p[2] and abs(q[4] - p[4]) < 60 and abs(q[5] - p[5]) < 60:
                dup = q
                break
        if dup is None:
            kept.append(p)
        elif p[0] in fp_ids and dup[0] not in fp_ids:
            kept[kept.index(dup)] = p
    pois = kept

    # ---- 连通性修复：把起点和所有 POI 吸附到主连通分量 ----
    # OSM 里园区步道与园外绿道可能只在远处相连，按坐标取“最近节点”会落到孤立片段上。
    adj = {}
    for e in edges:
        adj.setdefault(e[1], []).append(e[2])
        adj.setdefault(e[2], []).append(e[1])
    seen = set()
    comps = []
    comp_of = {}
    for n in node_xy:
        if n in seen:
            continue
        stack = [n]
        seen.add(n)
        comp = []
        while stack:
            u = stack.pop()
            comp.append(u)
            for v in adj.get(u, []):
                if v not in seen:
                    seen.add(v)
                    stack.append(v)
        comps.append(comp)
        for u in comp:
            comp_of[u] = comp
    # 主分量 = 包含 POI 最多的那个分量（园区步道与园外道路在 OSM 里可能并不连通）
    poi_count = {}
    for p in pois:
        c = comp_of.get(p[9])
        if c is not None:
            poi_count[id(c)] = poi_count.get(id(c), 0) + 1
    main_comp = max(comps, key=lambda c: poi_count.get(id(c), 0)) if comps else []
    main_set = set(main_comp)

    def snap(nid):
        if nid in main_set or not main_comp:
            return nid
        x, y = node_xy[nid]
        return min(main_comp, key=lambda n: (node_xy[n][0] - x) ** 2 + (node_xy[n][1] - y) ** 2)

    start_nid = snap(start_nid)
    # 闭环路线（F8）要求起点能回到自己；个别园区入口在 OSM 里是单行线（如颐和园新建宫门），
    # 起点会落进只有 1 个节点的 SCC。若起点 SCC 明显偏小，改选最近的大 SCC 节点。
    walk_adj = {}
    walk_rev = {}
    for e in edges:
        if e[6] & 1:
            walk_adj.setdefault(e[1], []).append(e[2])
            walk_rev.setdefault(e[2], []).append(e[1])
    visited = set()
    order = []
    for root in node_xy:
        if root in visited:
            continue
        visited.add(root)
        stack = [(root, 0)]
        while stack:
            u, i = stack[-1]
            nxts = walk_adj.get(u, ())
            if i < len(nxts):
                stack[-1] = (u, i + 1)
                v = nxts[i]
                if v not in visited:
                    visited.add(v)
                    stack.append((v, 0))
            else:
                order.append(u)
                stack.pop()
    seen2 = set()
    comps2 = []
    for root in reversed(order):
        if root in seen2:
            continue
        seen2.add(root)
        comp = []
        st = [root]
        while st:
            u = st.pop()
            comp.append(u)
            for v in walk_rev.get(u, ()):
                if v not in seen2:
                    seen2.add(v)
                    st.append(v)
        comps2.append(comp)
    comp_of2 = {}
    for comp in comps2:
        for u in comp:
            comp_of2[u] = comp
    largest_scc = max(comps2, key=len) if comps2 else []
    start_scc = comp_of2.get(start_nid, [])
    if largest_scc and len(start_scc) * 2 < len(largest_scc):
        sx0, sy0 = node_xy[start_nid]
        old_start = start_nid
        start_nid = min(largest_scc, key=lambda n: (
            (node_xy[n][0] - sx0) ** 2 + (node_xy[n][1] - sy0) ** 2))
        print(f"   起点 SCC 过小（{len(start_scc)} 节点），改选最近主 SCC 节点 "
              f"{old_start} → {start_nid}（SCC {len(largest_scc)} 节点）", flush=True)
    for p in pois:
        p[9] = snap(p[9])
    print(f"   主连通分量 {len(main_comp)} / {len(node_xy)} 节点（POI {poi_count.get(id(main_comp), 0)} 个），"
          f"起点吸附后 = {start_nid}", flush=True)

    # ---- 设施下限兜底：模板必须先达标才能实例化 ----
    # 无名设施已尽量从 OSM 收进来；仍不足 50 个或 10 种时，沿主连通分量节点补通用服务设施。
    fp_ids = {f[0] for f in footprints}
    fac = [p for p in pois if p[0] not in fp_ids]
    cats = {p[3] for p in fac}
    generic = [
        (8, "公共卫生间"), (6, "小卖部"), (5, "餐饮点"), (7, "咖啡点"),
        (16, "游客服务点"), (17, "电瓶车站"), (13, "停车场"), (18, "游船码头"),
        (20, "住宿点"), (19, "ATM"), (22, "邮政服务点"), (14, "医务点"),
        (15, "打印点"), (12, "快递点"), (11, "出入口"),
    ]
    extra = []
    k = 0
    while len(fac) + len(extra) < 50 or len(cats | {c for c, _ in extra}) < 10:
        if k >= 200:
            break
        extra.append(generic[k % len(generic)])
        k += 1
    if extra:
        names = {p[2] for p in pois}
        for i, (cat, base) in enumerate(extra):
            name = base
            if name in names:
                n = 2
                while ("%s%d" % (base, n)) in names:
                    n += 1
                name = "%s%d" % (base, n)
            names.add(name)
            nid = main_comp[(i * 41 + 7) % len(main_comp)] if main_comp else start_nid
            x, y = node_xy[nid]
            add_poi(name, cat, x, y, nid)
        print(f"   补充通用设施 {len(extra)} 个（OSM 数据不足 50 个/10 种）", flush=True)

    # 初始视野（本地坐标 bbox）
    vx1, vy1 = project(sc["view"][0], sc["view"][1], lat0, lon0)
    vx2, vy2 = project(sc["view"][2], sc["view"][3], lat0, lon0)
    view = (min(vx1, vx2), min(vy1, vy2), max(vx1, vx2), max(vy1, vy2))
    print(f"   面域 {len(areas)}，POI {len(pois)}，startNode={start_nid}", flush=True)
    return dict(id=sid, name=sc["name"], type=sc["type"], start=start_nid,
                heat=sc["heat"], rating=sc["rating"], view=view,
                nodes=nodes, edges=edges, pois=pois, areas=areas, footprints=footprints)


def simplify_indices(pts, tol):
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        i0, i1 = stack.pop()
        if i1 <= i0 + 1:
            continue
        x0, y0 = pts[i0]
        x1, y1 = pts[i1]
        dx, dy = x1 - x0, y1 - y0
        norm = math.hypot(dx, dy) or 1e-9
        best, bi = 0.0, -1
        for k in range(i0 + 1, i1):
            x, y = pts[k]
            d = abs(dx * (y0 - y) - (x0 - x) * dy) / norm
            if d > best:
                best, bi = d, k
        if best > tol:
            keep[bi] = True
            stack.append((i0, bi))
            stack.append((bi, i1))
    return [i for i, k in enumerate(keep) if k]


def simplify_keep_shared(pts, ids, shared, tol):
    """按共享节点/端点分段做 DP 简化，保证拓扑不被简化切断。"""
    n = len(pts)
    anchors = [0]
    for i in range(1, n - 1):
        if ids[i] in shared:
            anchors.append(i)
    anchors.append(n - 1)
    keep = set()
    for a, b in zip(anchors, anchors[1:]):
        seg = pts[a:b + 1]
        for k in simplify_indices(seg, tol):
            keep.add(a + k)
    keep.add(n - 1)
    return sorted(keep)


def main():
    scenes = []
    rid = {"node": 0, "poi": 0}   # 跨场景全局递增，避免 id 冲突
    for sc in SCENES:
        print(f"=== 场景 {sc['id']} {sc['name']}", flush=True)
        scenes.append(build(sc, rid))

    def dump(name, header, rows):
        with open(os.path.join(DATA, name), "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(header)
            w.writerows(rows)

    dump("scenes.csv", ["id", "name", "type", "startNode", "heat", "rating",
                        "viewMinX", "viewMinY", "viewMaxX", "viewMaxY"],
         [[s["id"], s["name"], s["type"], s["start"], s["heat"], s["rating"],
           round(s["view"][0], 1), round(s["view"][1], 1),
           round(s["view"][2], 1), round(s["view"][3], 1)] for s in scenes])
    dump("nodes.csv", ["id", "sceneId", "x", "y", "kind"],
         [n for s in scenes for n in s["nodes"]])
    dump("edges.csv", ["sceneId", "from", "to", "len", "v0", "cong", "vehMask", "roadType"],
         [e for s in scenes for e in s["edges"]])
    dump("poi.csv", ["id", "sceneId", "name", "cat", "x", "y", "heat", "rating", "tags",
                     "nodeId", "w", "h"],
         [p for s in scenes for p in s["pois"]])
    # 面域：变长列
    with open(os.path.join(DATA, "areas.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["sceneId", "kind", "x1", "y1", "x2", "y2", "..."])
        for s in scenes:
            w.writerows(s["areas"])
    with open(os.path.join(DATA, "footprints.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["poiId", "x1", "y1", "x2", "y2", "..."])
        for s in scenes:
            w.writerows(s["footprints"])

    for s in scenes:
        print(f"场景 {s['id']} {s['name']}: nodes={len(s['nodes'])} edges={len(s['edges'])} "
              f"pois={len(s['pois'])} areas={len(s['areas'])} footprints={len(s['footprints'])}")


if __name__ == "__main__":
    try:
        main()
    except Exception as e:  # noqa: BLE001
        print("FAILED:", repr(e)[:600])
        sys.exit(1)
