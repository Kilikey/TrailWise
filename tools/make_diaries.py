"""生成 F10–F14 的种子日记 data/diaries.csv（24 条）与 data/media/ 示例图片。

字段：id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp
- text 保持单行（真实换行由应用转义为 \\n）；comp 由应用首次保存/压缩时补齐。
- 若 data/diaries.csv 已存在且 title+text 未变，重跑时保留原 comp（避免冲掉“压缩存档”结果）。
- media 只存相对路径；示例图片从 docs/shot_*.png 复制到 data/media/。
- 固定数据，重复运行结果一致。

运行：python tools/make_diaries.py
"""
import csv
import os
import shutil
from datetime import datetime, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data")
DOCS = os.path.join(ROOT, "docs")
MEDIA = os.path.join(DATA, "media")

# 8 个兴趣位：1 历史人文 / 2 自然风光 / 4 美食 / 8 购物 /
#             16 休闲娱乐 / 32 运动健身 / 64 校园学习 / 128 摄影打卡
H, N, F, S, L, SP, C, P = 1, 2, 4, 8, 16, 32, 64, 128

# 复制到 data/media 的示例图（只存相对路径）
IMAGES = {
    "yhy_route.png": "shot_route_f6.png",
    "yhy_tour.png": "shot_tour.png",
    "yhy_mixed.png": "shot_route_mixed.png",
    "yhy_tour_mixed.png": "shot_tour_mixed.png",
}

def ts(y, m, d, hh=10, mm=0):
    return int(datetime(y, m, d, hh, mm, tzinfo=timezone.utc).timestamp())

# title, authorId, sceneId, tags, heat, scoreCnt, avgScore, media, createdAt, text
DIARIES = [
    ("颐和园清晨：从新建宫门到昆明湖", 1, 1, H | N | P, 4820, 46, 4.9, "media/yhy_route.png",
     ts(2026, 11, 2, 8), "早上八点从新建宫门进园，沿着昆明湖边慢慢走，风里已经有初冬的凉意。十七孔桥在晨光里很安静，适合带相机来拍倒影。提醒：景区十点后人明显变多，建议早点出发。"),
    ("昆明湖边的十七孔桥日落", 3, 1, N | P, 3560, 32, 4.8, "media/yhy_tour.png",
     ts(2026, 10, 18, 17), "傍晚五点半到十七孔桥，太阳落到西山后面，湖面被染成金色。桥上人不少，但往南走两百米就能找到空位。拍照建议用长焦压缩桥洞和落日。"),
    ("圆明园遗址漫步：一半是历史，一半是秋天", 1, 142, H | N | P, 2980, 28, 4.7, "",
     ts(2026, 10, 26, 9), "从南门进圆明园，先看西洋楼遗址，再沿福海走一圈。秋天的银杏和芦苇很好看，历史感也很强。园子很大，穿舒服的鞋，带够水。"),
    ("清华园骑行：从二校门到荷塘月色", 10, 106, SP | C | P, 4310, 39, 4.9, "",
     ts(2026, 11, 8, 15), "借了一辆共享单车从二校门一路骑到荷塘，沿途的梧桐大道特别出片。校园里骑车比走路省力很多，但要注意减速带和行人。荷塘边的朱自清亭值得停一会儿。"),
    ("奥森公园慢跑十公里", 9, 3, SP | N, 1870, 21, 4.6, "",
     ts(2026, 9, 20, 7), "早上七点的奥森人不多，从南园跑到北园再折返刚好十公里。空气很好，沿途有补水点。跑完在湖边拉伸，看太阳升起来，元气满满的一天。"),
    ("天坛祈年殿与回音壁", 4, 71, H | P, 2670, 25, 4.8, "",
     ts(2026, 8, 15, 10), "祈年殿的蓝色琉璃瓦在阳光下特别醒目，回音壁真的要贴着墙小声说话才听得清。建议请个讲解或者提前做点功课，历史故事会让游览更有意思。"),
    ("北海划船看白塔", 5, 141, N | L | P, 2240, 19, 4.7, "",
     ts(2026, 7, 12, 16), "下午租了一条脚踏船，在湖面上看白塔和琼华岛，风很舒服。船票按小时计，记得看好时间。上岸后去仿膳附近转了转，很多老北京小吃。"),
    ("北大未名湖边的咖啡时光", 6, 36, C | F | L, 3120, 27, 4.8, "",
     ts(2026, 11, 20, 14), "在未名湖边找了一家安静的咖啡店，点了一杯拿铁和一块芝士蛋糕。窗外是博雅塔的倒影，适合写日记和整理照片。校园需要预约，记得提前查好入校政策。"),
    ("景山万春亭俯瞰紫禁城", 11, 2, H | P, 3890, 35, 4.9, "",
     ts(2026, 10, 3, 17), "爬到万春亭大约十五分钟，俯瞰故宫中轴线的视角非常震撼。傍晚光线最好，但人也最多。建议带长焦，拍出来的层层屋顶很有层次感。"),
    ("颐和园西堤赏荷", 7, 1, N | P, 1560, 16, 4.5, "",
     ts(2026, 7, 28, 9), "夏天来颐和园一定要走西堤，荷花连着昆明湖，远处是玉泉山的塔影。早上光线柔和，人比东宫门少很多。带了驱蚊水，湖边蚊子还是有点多。"),
    ("圆明园西洋楼遗址打卡", 8, 142, H | P, 2100, 22, 4.6, "",
     ts(2026, 9, 6, 11), "第一次来圆明园，西洋楼遗址的残柱比照片里更有冲击力。旁边的展览馆讲得很清楚，建议先看展再逛遗址。园区很大，可以坐电瓶车。"),
    ("清华食堂美食地图", 6, 106, F | C, 2780, 30, 4.7, "",
     ts(2026, 10, 22, 12), "紫荆园、桃李园、听涛园都去了一遍，麻辣香锅和铁板饭都很稳。价格对学生来说很友好，游客可以在部分食堂扫码支付。中午十二点人最多，错峰体验更好。"),
    ("奥森秋日银杏大道", 3, 3, N | P, 2410, 24, 4.7, "",
     ts(2026, 11, 5, 15), "十一月初的奥森银杏正好，南园东门的银杏大道金灿灿的。下午逆光拍叶子特别透亮，很多人在野餐。周末停车位紧张，建议坐地铁来。"),
    ("天坛晨练：跟着大爷大妈打太极", 9, 71, SP | L, 1320, 14, 4.5, "",
     ts(2026, 6, 28, 7), "早上六点半的天坛特别有生活气息，长廊里有人唱戏、跳舞、打太极。跟着人群比划了半小时，虽然动作不标准，但心情很好。这就是北京公园的日常。"),
    ("北海公园的猫与长廊", 12, 141, L | P, 1980, 18, 4.6, "",
     ts(2026, 8, 30, 14), "从北门进北海，沿着长廊走，遇到三只不怕人的猫。长廊上的彩画很有细节，慢慢看能逛很久。湖边的柳树和游船特别上镜。"),
    ("颐和园昆明湖骑行环湖", 9, 1, SP | N | P, 3640, 34, 4.8, "media/yhy_mixed.png",
     ts(2026, 10, 11, 9), "租了自行车从新建宫门出发，沿东堤骑到十七孔桥，再绕昆明湖一段。骑行道和步行道有些混行，速度别太快。湖边风大，带件薄外套。"),
    ("北大红楼与校园漫步", 4, 36, H | C | P, 1750, 17, 4.6, "",
     ts(2026, 9, 14, 10), "在北大校园里慢慢走，从西门到红楼，再到静园草坪。校园里的老建筑很有味道，路边的银杏开始变黄。记得提前预约入校。"),
    ("景山脚下的老北京小吃", 6, 2, F | H, 2160, 23, 4.5, "",
     ts(2026, 11, 16, 12), "逛完景山从西门出来，找了一家小馆子吃炸酱面和豆汁儿。炸酱面很香，豆汁儿第一口有点挑战，但配焦圈还不错。景区周边价格略贵，可以多走两条街。"),
    ("圆明园荷花池写生", 11, 142, N | P, 1430, 15, 4.6, "",
     ts(2026, 7, 20, 8), "带着速写本在荷花池边坐了一个上午，荷叶上的水珠和远处的遗址很入画。早上人少，光线也柔和。夏天记得带遮阳帽和水。"),
    ("清华艺术博物馆半日", 8, 106, L | C, 1690, 16, 4.7, "",
     ts(2026, 12, 1, 13), "艺术博物馆的常设展和特展都值得看，建筑设计本身也很漂亮。不用赶时间，可以在展厅慢慢逛。逛完去校园里的咖啡店坐坐，安静地整理照片。"),
    ("颐和园雪后初晴", 1, 1, N | P, 5120, 52, 4.9, "media/yhy_tour_mixed.png",
     ts(2026, 12, 9, 9), "下雪后的颐和园完全是另一种样子，佛香阁和昆明湖都安静下来。雪后路滑，尽量穿防滑鞋。早上九点前光线最好，人也最少。"),
    ("北海公园夜游", 3, 141, N | L | P, 2070, 20, 4.6, "",
     ts(2026, 8, 22, 19), "傍晚进北海，等白塔亮灯。湖面上倒映着灯光，散步很惬意。夜游的人比白天少，注意闭园时间。"),
    ("奥森露营野餐", 2, 3, F | L, 2340, 22, 4.7, "",
     ts(2026, 9, 28, 11), "约了几个朋友在奥森草坪野餐，带了饭团、水果和热茶。公园里可以搭帐篷的区域有规定，记得看指示牌。周末人不少，早点去占位置。"),
    ("天坛古柏下读书", 10, 71, H | C, 1260, 13, 4.5, "",
     ts(2026, 11, 23, 10), "带了一本书在天坛的古柏下坐了一个上午，周围很安静，偶尔有鸟叫。历史建筑和日常阅读放在一起，感觉很奇妙。风大的时候记得添衣。"),
]

SCENES = {}
with open(os.path.join(DATA, "scenes.csv"), encoding="utf-8-sig", newline="") as f:
    for r in csv.DictReader(f):
        SCENES[int(r["id"])] = r["name"]

USERS = []
with open(os.path.join(DATA, "users.csv"), encoding="utf-8-sig", newline="") as f:
    for r in csv.DictReader(f):
        USERS.append(int(r["id"]))

def main():
    os.makedirs(MEDIA, exist_ok=True)
    for old in ("recommend.png", "scene2.png", "tour_loop.png", "mixed_route.png"):
        old_path = os.path.join(MEDIA, old)
        if os.path.exists(old_path):
            os.remove(old_path)
    for dst, src in IMAGES.items():
        sp = os.path.join(DOCS, src)
        if os.path.exists(sp):
            shutil.copyfile(sp, os.path.join(MEDIA, dst))
        else:
            print("警告：缺少示例图", sp)
    # 去重并检查作者/场景/标题
    titles = set()
    for row in DIARIES:
        title, uid, sid = row[0], row[1], row[2]
        if title in titles:
            raise SystemExit("重复标题: " + title)
        titles.add(title)
        if uid not in USERS:
            raise SystemExit(f"作者 {uid} 不存在")
        if sid not in SCENES:
            raise SystemExit(f"场景 {sid} 不存在")
    # 保留已有存档：title+text 完全一致的旧行沿用 comp
    old_comp = {}
    old_path = os.path.join(DATA, "diaries.csv")
    if os.path.exists(old_path):
        with open(old_path, encoding="utf-8-sig", newline="") as f:
            for r in csv.DictReader(f):
                old_comp[(r.get("title", ""), r.get("text", ""))] = r.get("comp", "")
    with open(os.path.join(DATA, "diaries.csv"), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "userId", "sceneId", "title", "text", "media", "heat", "scoreSum",
                    "scoreCnt", "createdAt", "tags", "comp"])
        for i, (title, uid, sid, tags, heat, cnt, avg, media, created, text) in enumerate(DIARIES, start=1):
            score_sum = int(round(avg * cnt))
            w.writerow([i, uid, sid, title, text, media, int(heat), score_sum, cnt, created,
                        int(tags) & 255, old_comp.get((title, text), "")])
    print(f"生成 {len(DIARIES)} 条日记，{len(SCENES)} 个候选场景，{len(USERS)} 个作者；"
          f"图片 {len(IMAGES)} 张 → {MEDIA}")

if __name__ == "__main__":
    main()
