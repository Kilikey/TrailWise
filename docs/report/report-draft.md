# 《数据结构》大作业报告

**题目：行迹 TrailWise —— 基于真实路网的个性化旅游与校园导览系统**

- 小组成员：闭君耀、石同学、王同学
- 完成日期：2026-12-23
- 代码仓库：<https://github.com/Kilikey/TrailWise>
- 运行环境：Windows 11 / C++17 / Qt 6.11.1 / MinGW 13.1 / CMake + Ninja

---

## 1 任务描述

### 1.1 选题与目标用户

「行迹 TrailWise」是一个面向**游客与校园访客**的个性化导览系统：用户在地图上浏览 210 个真实场景（景区/校园），
搜索景点与服务设施，按兴趣获得推荐，规划步行/自行车/电瓶车/混合交通路线，多目标闭环游览，并记录、检索、评分旅游日记，
还可以根据日记与照片生成一段“旅游动画”。

目标用户包括：第一次到颐和园/圆明园/天坛等景区的游客、想探索校园的访客与新生、以及希望记录旅途的学生。
差异化点是**真实 OSM 路网 + 时变拥挤度 + 多交通换乘 + 多点 TSP + 日记/AIGC**，而不是简单的地点列表。

### 1.2 数据与规模

- **210 个场景**：**210 张互不相同的真实 OSM 独立地图**（闭/王/石各 70；校园 105 / 景区 105），一图一目录 `maps/<owner>/<id>/`，经 `tools/merge_maps.py` 合并为 `data/`；原有 7 套模板保留在 `data_templates/` 作对照。
- **规模**：1,034,868 节点、2,068,007 条有向边、28,644 个 POI、69,144 个面域、7,618 个建筑轮廓；CSV 约 125 MB（含媒体约 127 MB）；合并时剔除 41 条孤立 footprint。
- **用户**：12 个账号（含 1 个 admin），salt + SHA-256 口令散列，8 位兴趣掩码；支持登录、注册、失败锁定、按用户兴趣推荐。
- **日记**：24 条种子日记（12 位作者、8 个目的地场景）+ 4 张示例图；Huffman 存档；8 位兴趣掩码（与 POI 共用同一套标签位）。
- **大地图（2026-12-28）**：原始 `data/` 仍为 210 张独立底图；运行时由 `AppService::buildWorldScene()` 读取 `data/world_origins.csv`（210 个入口经纬度）派生第 211 个“大地图 · 全国景点连通”场景，含 210 个入口节点/POI 与自写 Kruskal 生成的 209 条入口连通边（418 有向边）。默认先显示大地图；点入口→「进入景点」进入该景点内部真实地图。
- **数据体检**：`tools/check_scenes.py` 总体 PASS（场景 210/210、POI 标签、用户 12≥10、时变拥挤度 60,480 行、日记 24 条与媒体/存档）。
  建筑口径（2026-12-22 更新）：具名建筑 POI（`footprints`）+ `areas.csv` 中 `kind=4` 的无名真实建筑面域（互斥、不重复计）；独立地图重做与 `check_scenes.py` 均按此口径。

### 1.3 分工与完成情况

| 成员 | 主要任务 | 完成情况 |
| --- | --- | --- |
| 闭君耀 | 路线线 F5–F8（含时变/多交通/多点 TSP）、E4–E7、集成与合 main、总报告统稿 | 已完成；E4–E7 入库 |
| 石同学 | 数据 210 场景、推荐/搜索/周边 F1/F2/F4/F9、F10/F11 索引、E1–E3/E8、数据字典 | F1/F2/F4/F9、F10/F11 索引、E1–E3/E8 已完成；数据字典见 README 与第 4 章 |
| 王同学 | 日记 F12–F15、AIGC、行迹小助手（提高项）、界面、E9–E11、用户手册、报告第 6–8 章 | 已完成；E9–E11 入库，报告/手册/小论文草稿已产出 |

> 实际开发中借助 AI 编码代理（DeepSeek Harness）完成部分实现/调试/实验，记录见 `docs/llm-log/2026-12-16.md` 与 `docs/llm-log/AIGC.md`。

---

## 2 功能需求说明和分析

课程 PPT 要求的功能均已实现（除 AIGC 外 15 项；AIGC 另列）：

| 编号 | 功能 | 输入 → 输出 | 约束 / 说明 |
| --- | --- | --- | --- |
| F1 | 个性化推荐 | 用户兴趣掩码/场景 → Top-10 POI | 兴趣 ∩ 类别 + 评分/热度；top-K 用小顶堆，不完整排序 |
| F2 | 推荐随热度动态变化 | 点赞 +100 热度 → 推荐重算 | 版本号 + 惰性 top-K 重算；不是增量堆 |
| F3 | 名称/类别/关键字查询 | 关键字/类别 → POI 列表 | 名称哈希、前缀 Trie、bigram 倒排、类别/兴趣位图；大小写归一 |
| F4 | 多关键字联合 + 排序策略 | 空格分隔多词、排序键 → 结果 | 多关键字 AND；综合/热度/评分；结果稳定排序 |
| F5 | 单目标最短距离 | 起点、终点、方式 → 路径/里程/时间 | 二叉堆 Dijkstra；vehMask 过滤 |
| F6 | 最短时间（96 时间片） | 出发片 0..95 → 时间依赖路线 | 走/骑/电瓶车；拥挤度 factor × 速度；15 分钟粒度 |
| F7 | 多交通混合 | 方式混合 + 出发片 → 分段路线 | 3 层状态图 V→3V；换乘时间与站点约束；分段着色 |
| F8 | 多点闭环 | 起点 + 最多 8 个目标 → 访问顺序/总览/gap | 全排列（≤8）、Held-Karp（≤14）、分支限界（≤18）、最近邻+2-opt |
| F9 | 周边设施 | 当前点 + 类别/距离 → 300 m 内设施 | 截断 Dijkstra + 距离堆 + 类别过滤；支持类别名 |
| F10 | 日记标题精确查找 | 标题 → 日记 | 标题哈希；同名取最新 |
| F11 | 日记全文检索 | 关键词 → 日记 | bigram 倒排 + 子串复核；大小写不敏感；按热度排序 |
| F12 | 日记排序 | 排序键 → 日记列表 | 目的地/热度/评分；稳定排序 |
| F13 | 日记无损压缩 | 正文 → comp；comp → 原文 | Huffman（静态/自适应/原文）+ Base64；往返校验 |
| F14 | 日记推荐 | 用户兴趣/热度 → Top-10 日记 | 兴趣 ∩ 日记 tags + 评分/热度；无命中回退全部 |
| F15 | 用户与登录 | 用户名/口令 → 会话 | salt + SHA-256；失败 5 次锁 30 秒；注册写回 users.csv |
| AIGC | 旅游动画 | 日记 + 图片 → 动画 | 外部模型可配置生成分镜字幕；无 key/失败本地 Qt 兜底 |
| 提高项 | 行迹小助手 | 一句话 → 场景/方式/时间/路线 | **可选 DeepSeek 在线真 AI + 本地规则回退**；模型只做理解/选点/解释，单点走 `routeTime`，多目标走 F8 多点闭环 |
| 提高项 | 北京大地图（离线跨场景导航） | 主窗口「跨场景导航」→ 210 个场景点、选起终点、跨场景路线、进入场景 | 离线静态底图 + 构建期高德路线缓存；205 个场景入图，5 个远郊点只展示；不替代场景内导航 |

非功能需求：

- **性能**：新数据启动加载约 14 s；搜索/推荐/路线单次毫秒级；`test_core` 1671 项（约 30–85 s，随磁盘/安全软件波动）；E11 50 并发只读 p95 0.639 ms，单独运行进程工作集约 221.5 MB。
- **数据真实性与可复现**：OSM 真实独立地图（`maps/` → `tools/merge_maps.py` → `data/`）；`fetch_work_maps.py` / `merge_maps.py` / `build_congestion.py` / `check_scenes.py` 可重建与体检（7 套模板与 `fetch_osm.py` / `build_scenes.py` 保留作对照）。
- **可用性**：自绘地图 + 卡片式 UI；主流程（搜索→详情→路线/周边/推荐/多点/日记/AIGC）均可鼠标完成；错误有提示。
- **健壮性**：CSV 转义/引号/换行、空数据、权限、格式校验、Huffman 单符号/二进制往返、登录锁定、AIGC 超时/回退。
- **边界**：不接真实交通/天气/地图 API；不联网也能演示；AIGC 外部模型需自备 key。

核心算法：二叉堆 Dijkstra、时间依赖 Dijkstra、多交通状态扩展、TSP 四算法、bigram 倒排 + 子串复核、Huffman；LZSS 仅在 E10 基准中作对比。

---

## 3 总体方案设计说明

### 3.1 分层架构

```
ui（Qt Widgets） → service（AppService / Diary） → algo（Dijkstra / TimeRoute / Tsp / TopK）
                                              → index（SceneIndex / DiaryIndex）
                                              → store（DataStore）
→ core（Vector / Heap / StrMap / Bitmap / Graph / SHA-256 / Huffman）
```

- `core/algo/index/store` 不依赖 Qt，可独立单测与基准；`ui` 只通过 `AppService` 访问数据。
- 自研容器：`Vector`、`Heap`、`StrMap`（链式哈希）、`Bitmap`、`Graph`（邻接表）；按计划书 3.1 自研边界实现，避免核心层使用 STL 容器。
- 两套索引：`SceneIndex`（名称哈希、前缀 Trie、bigram 倒排、类别/兴趣位图）与 `DiaryIndex`（标题哈希、日记 bigram 倒排）。

### 3.2 数据流

1. `DataStore` 读 `data/*.csv` → `SceneData`（图、POI、面域、轮廓、拥挤度）与用户表；`AppService::load` 同时加载 `diaries.csv` 并建 `DiaryIndex`。
2. 地图交互 → `MapCanvas` 命中 POI → `AppService` 查询/路线/周边/TSP → 界面卡片/路线绘制。
3. 登录/注册 → 用户会话（当前用户下标、兴趣掩码）→ 推荐/日记权限。
4. 日记 CRUD/评分/浏览 → 内存模型 + 写回 CSV；Huffman 存档；AIGC 读日记/媒体 → 外部接口或本地动画。
5. 写操作（日记/评分/浏览/压缩）用全量重写 `diaries.csv`（24 条量级；规模大时需改为事务/批量）。

### 3.3 界面结构

- 主窗口：全屏地图（拖拽/缩放/点选/路线/多点编号），顶部品牌/场景切换/账号 chip/搜索/类别/排序/推荐/多点/日记/小助手；左 POI 卡/路线卡/多点卡；右侧图层/定位/缩放；底比例尺/OSM 署名。
- 日记窗口：左列表 + 右详情；搜索/排序/推荐/我的日记/压缩存档/写日记；编辑器；AIGC 动画窗口。
- 调试参数（`--shot`、`--scene`、`--route-poi`、`--tour-pois`、`--diary*` 等）用于截图与验收。

### 3.4 构建与目标

- `ds_core`（静态库）、`travel`（Qt 界面）、`test_core`（核心/日记/压缩测试）、`bench_core`（E1–E11；仅 bench 链接 Threads/psapi）。
- `dist/` 打包独立 exe + Qt DLL + data；`tools/run_experiments.ps1` 一键复现实验；`tools/make_*.py` 生成数据。

---

## 4 数据结构说明和数据字典

### 4.1 核心数据结构

| 结构 | 用途 | 关键点 / 复杂度 |
| --- | --- | --- |
| `Vector<T>` | 动态数组 | 自研；连续内存；支持 move/reserve；核心层禁用 STL 容器 |
| `Heap<T,Cmp>` | 小顶堆 | Dijkstra、Top-K、Huffman 建树、推荐/距离 top-K；O(log n) |
| `StrMap<V>` | 链式哈希（string→V） | 名称/标题/bigram 倒排；FNV-1a；负载因子 3/4 重哈希 |
| `Bitmap` | 位图 | 类别/兴趣过滤、多关键字求交；按 64 位字压缩 |
| `Graph` | 邻接表有向图 | 节点、边（len、v0、cong、vehMask、roadType）；邻接边数组 |
| `SceneIndex` | POI 搜索 | 名称哈希 + 前缀 Trie + bigram 倒排 + 类别/兴趣位图；F1/F3/F4/F9 |
| `DiaryIndex` | 日记索引 | 标题哈希（同名→最新）+ 字节 bigram 倒排；倒排链按 id 升序；查询取最短链有序归并 + 子串复核 |
| `Huffman` | F13 压缩 | 静态语料表/自适应树/原文三选一；1 B 模式 + 4 B 长度 + 位流；Base64 入库 |
| LZSS（bench 内） | E10 对比 | 4KB 窗口、最长 18B、Hash 链；只在 `bench_core` 中实现，不参与生产 F13 |
| `Tsp` | F8 闭环 | 全排列/Held-Karp/分支限界/最近邻+2-opt；代价矩阵 n×n |
| `TimeRoute` | F6/F7 | 96 时间片 + 3 层交通状态；V→3V 状态扩展；换乘 |

### 4.2 数据字典（`data/*.csv`，UTF-8）

| 文件 | 列 / 含义 |
| --- | --- |
| `scenes.csv` | `id,name,type,startNode,heat,rating,viewMinX,viewMinY,viewMaxX,viewMaxY`；`startNode` 为全局节点 id，装载时换算局部下标 |
| `nodes.csv` | `id,sceneId,x,y,kind`；局部米制坐标（等距圆柱投影，场景中心原点，y 向下） |
| `edges.csv` | `sceneId,from,to,len,v0,cong,vehMask,roadType`；双向道路存两条有向边；`vehMask` 位掩码（1 步行/2 自行车/4 电瓶车）；roadType 0 步道/1 主路/2 台阶窄巷 |
| `poi.csv` | `id,sceneId,name,cat,x,y,heat,rating,tags,nodeId,w,h`；`cat` 1..22；`tags` 8 位兴趣掩码；`nodeId` 为图节点 |
| `footprints.csv` | `poiId,x1,y1,x2,y2,…` 建筑真实轮廓（多边形） |
| `areas.csv` | `sceneId,kind,x1,y1,…` 面域：1 绿地/2 水面/3 运动场/4 普通楼宇/5 校园园区/6 步行广场 |
| `users.csv` | `id,name,salt,hash,interests,role`；`hash=sha256(salt+初始口令)`；12 个账号；`admin/user` |
| `congestion.csv` | `sceneId,roadType,slice,factor`；210×3×96=60,480 行；factor≈0.485–1.0，越小越堵；实际速度=v0×cong×factor×方式倍率 |
| `diaries.csv` | `id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp`；24 条；`media` 分号分隔相对路径；`tags` 8 位兴趣；`comp` Huffman+Base64，可空（加载时按需计算） |

**兴趣掩码（`Poi.tags` / `diaries.tags` / `users.interests`）**：
`1 历史人文 / 2 自然风光 / 4 美食 / 8 购物 / 16 休闲娱乐 / 32 运动健身 / 64 校园学习 / 128 摄影打卡`。

**日记文本转义**：真实换行在 CSV 中写 `\n`，反斜杠转义；标题/正文支持逗号与引号（CSV 引号转义）；加载还原。
**媒体**：`data/media/` 保存实际图片/视频，CSV 仅相对路径；`importMedia` 复制导入；示例 4 张颐和园截图。

---

## 5 各模块设计说明

### 5.1 搜索、推荐与周边（F1/F2/F3/F4/F9）

- `SceneIndex`：名称哈希 O(1) 精确；前缀 Trie O(前缀长度) 补全；bigram 倒排 + 位图求交做关键字候选；类别/兴趣位图过滤；`query` 对候选打分/排序。
- 推荐：兴趣掩码 → 兴趣位图 ∩ 类别位图 → 候选；评分 + 热度打分；`TopK` 小顶堆 O(n log k)，不完整排序；动态热度用版本号 + 惰性重算，`bumpHeat` 后下一次推荐刷新；点赞 +100。
- 搜索排序：综合/热度/评分；多关键字空格 AND；综合分 = 名称命中 + 类别/兴趣 + 热度/评分；稳定排序保证同分顺序。
- 周边：从当前位置截断 Dijkstra（距离阈值 300 m）+ 距离堆 + 类别过滤（支持类别名输入如“洗手间”“咖啡”）；POI 节点不可达时跳过。

### 5.2 路线与多点闭环（F5–F8）

- F5：二叉堆 + 懒惰删除 Dijkstra，`byTime` 可切换长度/时间；vehMask 过滤；弹出终点即停。E4 实测堆比线性选择快 55–61×。
- F6：`congestion.csv` 给出 96 个 15 分钟片、3 种 roadType 的 factor；时间依赖 Dijkstra 按到达时间取对应片的速度；支持步行/自行车/电瓶车；默认出发 08:00（第 32 片）。E5 实测 8/16 片到达误差 5%/12%，32 片 1.6%，96 片仅多约 1 KB 表。
- F7：状态 `(node, mode)`，3 层（步行/自行车/电瓶车）；换乘：取/还自行车 30/20 s、上/下电瓶车 60/30 s（仅站点 POI 17）；只允许在站点换电瓶车；混合路线按连续同方式分段着色、逐段拥挤度。E6 混合 25/25 可达；单层常不可达。
- F8：`tspSolve` 四种算法；代价矩阵来自同出发片各段 `routeTime` 时间；输出顺序、完整节点路径、总里程/总时间、gap、是否精确/截断；全排列 ≤8、Held-Karp ≤14、分支限界 ≤18（3M 节点上限）、NN+2-opt 任意规模；界面最多 8 目标，可拖动排序/删除/总览。E7 结果见第 6 章。
- 已知取舍：F8 以同一出发片的矩阵时间为准，不逐腿推进时间片；分支限界截断时 gap 相对下界。
- **大地图（D44）**：世界图只作为宏观入口层；210 个入口由 `world_origins.csv` 统一投影到米制平面，`Kruskal.h`（自写并查集 + 自写小顶堆）生成最小生成树连通；连线是入口连通示意，不是实测跨城道路；`MapCanvas` 对大地图入口默认可见，详情卡按钮世界图下改「进入景点」。默认视野取 0.5%–99.5% 分位，避免 1 个 490km 远端场景压扁北京主体，滚轮缩小可见远端。
- **A\* 与串匹配**：静态距离 `route(byTime=false)` 使用自写 `AStar.h`（h=0.85×欧氏距离，实测边长/直线最低约0.894，可采纳；时间/混合仍走 Dijkstra）；`SceneIndex::contains` 使用自写 KMP（`Kmp.h`）；TSP 的全排列 `nextPermutation` 与 2-opt 的区间反转也手写，不借助 `<algorithm>`。核心 `include/algo、include/core、src/core、src/index、src/service` 已复查 `std::sort / next_permutation / reverse / lower_bound / find_if` 等调用为 0（`std::swap/hypot` 等基础工具不计）。

### 5.3 旅游日记（F10–F14）

- 数据模型 `Diary`；`AppService` 提供 `add/update/delete`（本人或 admin）、`findDiaryByName`、`searchDiaries`、`listDiaries`、`listUserDiaries`、`recommendDiaries`、`rateDiary`、`viewDiary`、`compressAllDiaries`、`decompressDiary`、`importMedia`；写操作全量重写 `diaries.csv`。
- F10：`DiaryIndex` 标题哈希；同名取最新；删除时保留更早同名；与 `findByName` 一致。
- F11：字节 bigram（ASCII 小写归一）倒排；查询 bigram 求交，再逐候选子串复核，按热度降序；单字节/空查询回退全部（调用方复核）。**实测边界**：E9 中无命中/稀有词倒排优势明显（1 万篇 402.8× / 7.4×），但常见词候选接近全量时倒排可能略慢于线性（0.7×）；可优化方向：高频词直接线性/分块扫描、有序归并求交、先按热度分块早停。
- F12：排序键 0 目的地/1 热度/2 评分；评分 = scoreSum/scoreCnt；稳定排序；界面排序下拉；搜索时排序置灰。
- F13：Huffman 编码；格式 `[模式][4B 原始长度][载荷]`；静态表（24 条日记语料字节频次，每字节≥1）省树头、自适应树兜底、原文兜底，三者取最小；单符号/空串/二进制往返；Base64 写入 `comp`；`compressAllDiaries` 写回；`decompressDiary` 校验。**权衡**：真实 24 篇二进制 Huffman 3,474 B（78.2%，1.278×），但 Base64 后 4,656 B（超过原文 4,440 B）；1MB 长文 LZSS 1.772× 优于 Huffman 1.395×；随机字节时 Huffman 自动回退原文（仅多 5B 头）。E10 详述。
- F14：兴趣 ∩ 日记 tags，打分 `avg*100 + log10(heat+1)*40 + popcount(tags&mask)*4`；无命中回退全部；未登录按热度/评分；Top-10。F14 复用 F1 的兴趣掩码/热度思路。
- UI：`DiaryDialog` 列表/详情/搜索/排序/推荐/我的日记/压缩存档/解压校验/评分/编辑/删除/AIGC；编辑器（标题、210 目的地、8 兴趣、媒体导入、多行正文）；未登录提示；错误 QMessageBox；详情浏览次数 +1 并写回。
- 测试：Huffman、DiaryIndex 精确/全文/高频增删、日记服务（加载/检索/排序/推荐/评分/权限/压缩/媒体/重载）、真实 24 条集成；共 1671 项断言通过（LZSS 只在 bench 内，不影响生产测试）。

### 5.4 用户与权限（F15）

- `users.csv`：salt（16 位随机）+ `sha256(salt+password)`，不存明文；`login` 用 `StrMap` 查账号；连续 5 次失败锁 30 秒（内存）；注册校验用户名唯一、口令≥6 位，追加 CSV 并自动登录；当前用户/角色显示在账号 chip 与日记窗口。
- 权限：日记编辑/删除仅作者本人或 admin；未登录可浏览/搜索/推荐/看动画，写/评分提示登录；admin 可管理全部种子日记（闭君耀为 admin）。

### 5.5 AIGC 旅游动画

- 外部接口：`TRAILWISE_AIGC_ENDPOINT / _KEY / _MODEL`；POST `{model,prompt,diary:{title,scene,text}}`；6 秒超时；期望 `{"captions":[...]}`（兼容 `frames[].caption`、`text`）。
- 本地兜底：封面（渐变+标题/作者/日期）→ 图片帧（Ken Burns + 暗角 + 字幕）→ 文字摘录/多句 → 结尾；`QElapsedTimer` 按真实时间推进；暂停/重播/关闭；无图时纯文字分镜；状态栏显示来源。
- 验证：本地兜底截图 `docs/shot_aigc.png`；本地 mock HTTP 验证外部分支（`mock-travel-v1`，4 条 captions，`usedRemote=1`），截图 `docs/shot_aigc_remote.png`；真实外部模型因无 key 未调用；日志 `data/aigc_log.csv`（运行期，gitignore），说明见 `docs/llm-log/AIGC.md`。

### 5.6 行迹小助手（提高项：一句话规划路线）

- 入口：顶部「小助手」打开 `AssistantDialog`；一个输入框 + 三个示例 + 解析结果卡 + 「在地图上打开这条路线」。
- 核心本地 `ds::planRouteFromSentence(svc, currentScene, sentence, defaultDepart)`：确定性解析（无网络、不是 LLM）；**另加在线 DeepSeek 路径**：`AssistantDialog` 把用户原话 + 当前场景候选 POI 发给 DeepSeek，返回 JSON（mode/depart/targets/recommended/explanation），程序按真实 POI 白名单校验并执行「用户说一个→只保留1个」约束，再调用本地 `routeTime`/`tour`。无 key、断网、超时、HTTP/JSON 错误自动回退本地规则，并在“解析来源”显示。
  - 场景：完整 210 场景名优先，支持常用简称（`清华`/`北大`/`北邮`等）；不写场景名就沿用当前场景。
  - 方式：步行 / 自行车 / 电瓶车 / 混合关键词；支持简单否定词和多种方式同时出现（自动按混合）。
  - 时间：`HH:MM`、`10点/10点半/下午3点20分`；换算为 15 分钟时间片，未指定沿用当前出发片（默认 08:00）。
  - 地点：在当前场景 POI 名称中做最长匹配；同名取评分/热度最高；多个 POI 自动走 F8 多点闭环。
  - 无点名地点：识别类别词（咖啡/食堂/图书馆/洗手间/停车场等）或推荐意图（半日游/推荐三个必去景点），按评分 + 热度选 top-k；不写具体地点默认推荐 3 个景点。
- 界面确认后才应用：切换场景，设置方式/出发片；单点调用现有 `routeTime`，多个目标设置 `tourTargets_` 后调用 `tour(kTourAuto)`，复用路线卡/多点卡/地图高亮；不改变路线或 TSP 算法。
- 验证：`test_core` 的 `assistant` 组 33 条断言（场景/时间/方式/单点/多点/别名/类别/推荐/混合/空输入）；`test_core` **1671 项通过 / 0 失败**。在线实调截图 `docs/shot_assistant_online.png`（DeepSeek 选 3 点 + 解释）、`shot_assistant_offline.png`（本地）、`shot_assistant_fallback.png`（网络失败回退）、`shot_assistant_one.png`（一个→单点）；本地截图 `shot_assistant.png` 等。
- 配置：`%APPDATA%\TrailWise\ai_config.json`（apiKey/baseUrl/model）或 `TRAILWISE_AI_KEY`；`TRAILWISE_AI_OFFLINE=1` 强制离线；key 不入库。

### 5.6.x Apple 风格界面（2026-12-28）

- 暖白/暖灰/白卡片配色（`#FAFAF9` / `#F3F3F1` / `#FFFFFF`），主色 `#3478F6`、鼠尾草绿 `#68A68D`、柔和橙 `#F2A65A`；卡片圆角 18、细边框 `#E8E8E6`、轻阴影；Qt `Fusion` + 暖白 Palette。
- 主窗口左侧新增「探索北京」目的地栏（8 个推荐目的地、全部 210 场景入口、小助手入口）；地图水/绿/路网改为低饱和暖调；所有对话框沿用统一主题色；截图 `docs/shot_apple_main.png`、`shot_apple_scene.png`、`shot_apple_world.png`、`shot_apple_assistant.png`。

### 5.7 北京大地图（离线跨场景导航）

> 本节是顶部「跨场景导航」按钮打开的**离线高德底图 + 真实路线**层；默认启动的「大地图 · 全国景点连通」是 1.2/D44 的入口派生层（MST 入口连通、点入口进入景点），两者互补。

- 入口：主窗口顶部「跨场景导航」；对话框显示离线北京底图 + **210 个场景点**（205 个接入路线，5 个远郊展示点：18/32/101/167/168）。
- 数据（`data/`，提交到仓库）：`world_scenes.csv`（210 个锚点，GCJ-02；43 中央美术学院原 bbox 定位在 553 km 外，已用高德地址查询修正为望京校区）、`world_edges.csv`（k=4 场景级图 + 连通桥接，513 条边：296 步行、217 驾车，均由高德路线在构建期预取并精简折线）、`world_bg.png`（高德静态底图，构建期下载）、`world_meta.json`。
- 构建脚本 `tools/build_world.py`：高德 Web 服务 key 只从本机环境变量读，**不写入仓库**；运行时不联网。构建期坐标转换配额不足时改用本地 WGS84→GCJ-02 公式；高德仅用于 43 地址查询、路线、静态底图。检查脚本 `tools/check_world.py`：210/205/5、连通性、折线/距离、5 条示例路线全部 PASS。
- 路线：场景级 Dijkstra（距离最短）；显示总距离/预计耗时/方式/途经场景；>8 km 按驾车 30 km/h 估算耗时（明确标注），短路线保留高德路线耗时；远郊点不参与路线图。地图支持滚轮缩放、拖动、点标记设为终点、下拉搜索起点/终点、交换、重置；可一键「进入起点/终点场景」回单场景继续使用原 Dijkstra/TSP/多交通导航。
- 截图：`docs/shot_world_route.png`（颐和园→龙庆峡）、`shot_world_short.png`（颐和园→北京大学）、`shot_world_far.png`（远郊点提示）、`shot_world_main.png`（主窗口入口）。

### 5.7 界面与可用性

- 全屏自绘地图；圆角卡片、柔和阴影、统一蓝白主题；POI 水滴针/建筑轮廓；路线白描边 + 方式分段着色；卡片式操作；Esc/点空白收起；响应式布局（顶部 chip 换行/重排）。
- 调试入口：`--shot` 截图；`--scene`、`--route-poi`、`--tour-pois`、`--diary*`、`--shot-delay` 等；截图在 `docs/shot_*.png`。

---

## 6 应用范例执行结果及测试情况

### 6.1 功能截图

（截图文件位于 `docs/`，下图为部分主流程）

- 地图与搜索/推荐/周边：`shot_scene1.png`、`shot_search.png`、`shot_recommend.png`、`shot_nearby.png`
- 路线与时变/混合/多点：`shot_route_f6.png`、`shot_route_mixed.png`、`shot_tour.png`、`shot_tour_mixed.png`
- 日记与 AIGC：`shot_diary.png`、`shot_diary_editor.png`、`shot_diary_recommend.png`、`shot_diary_search.png`、`shot_aigc.png`、`shot_aigc_remote.png`
- 小助手：`shot_assistant.png`、`shot_assistant_route.png`、`shot_assistant_tour.png`
- 大地图：`shot_world.png`（默认入口连通层）
- 登录/注册/图层/场景菜单：`shot_login.png`、`shot_register.png`、`shot_layers.png`、`shot_scene_menu*.png`

![图 6-1 主地图界面（颐和园）](../shot_scene2.png)

![图 6-2 时变步行路线](../shot_route_f6.png)

![图 6-3 旅游日记](../shot_diary.png)

![图 6-4 AIGC 旅游动画（本地兜底）](../shot_aigc.png)

![图 6-5 行迹小助手：一句话解析](../shot_assistant.png)

![图 6-6 小助手应用：颐和园步行路线](../shot_assistant_route.png)

![图 6-7 小助手推荐：三个景点多点闭环](../shot_assistant_tour.png)

### 6.2 自动测试

- `test_core`：**1671 项通过 / 0 失败**，约 30 s；覆盖索引/朴素对拍、210 场景、推荐/动态热度/周边、SHA-256/登录注册/失败锁定/注册写盘、时变/混合、TSP 四算法对拍、Huffman、日记索引/服务/权限/压缩/媒体/重载、小助手解析。
- `check_scenes.py`：总体 PASS（210 场景、用户 12、拥挤度 60,480 行、日记 24 条、媒体/comp 合法）。
- 实验复现：`tools/run_experiments.ps1`（E1–E11，`bench_core`；不传参数全跑，传 `E9` 等只跑一组；全跑约 20 s + 数据装载约 10 s）。
- 验收材料：`docs/acceptance/`（19 个主流程走查截图、要求对照表、打包说明）；中文目录数据修复与 `--check-load` 冒烟通过。

### 6.3 对比实验结论

实验环境：Windows 11、Intel Core i5-11400H（6C/12T）、MinGW-w64 GCC 13.1、CMake Release；E1–E11 在同一台机器重跑，绝对耗时随负载波动约 10–20%。

| 编号 | 问题 | 关键结果 |
| --- | --- | --- |
| E1 | 排序：冒泡/插入/快排/归并/堆排/std::sort | 20k 时快排 0.64 ms、冒泡 108.6 ms；200k 时快排 8.65 ms、`std::sort` 7.24 ms |
| E2 | top-K：全排序 vs 小顶堆 | 28,644 POI 取前 10：全排序 0.872 ms vs top-K 0.014 ms（**61.5×**）；1M 取前 10 约 97.8×；K 越大优势越小 |
| E3 | 名称查找：顺序/二分/哈希/Trie/bigram | 28,644 名称：精确 0.0353→0.0001 ms（哈希，约 350×），前缀 0.0852→0.0008 ms（Trie），子串 0.585→0.023 ms；索引内存 0.11–7.67 MB（估算） |
| E4 | 线性选择 vs 二叉堆 Dijkstra | 颐和园/清华：堆快 **42.1–72.6×**（3.63→0.086 ms、7.20→0.099 ms） |
| E5 | 时间片 8/16/32/96 | 耗时 0.051–0.087 ms 基本不变；8/16 片到达时间平均误差 5.0%/5.2%、最大 12.0%/10.5%，32 片 1.6%；96 片仅多约 1 KB 表 |
| E6 | V vs 3V 状态扩展 | 状态 3×、转移 2.6×、耗时 3.1–3.2×；混合 25/25 可达（单层常不可达），圆明园 5/25 用上电瓶车 |
| E7 | TSP 四算法规模/质量 | Held-Karp k=14 约 12.5 ms；B&B 在 k≥14 达节点上限、k=18 仅 0.32% gap；NN+2-opt k=18 gap 0.32% |
| E8 | 范围查询：BFS / 截断 Dijkstra / 全图 | 300 m 清华：截断+堆 0.017 ms，全图 0.971 ms，线性选点 1.90 ms；BFS 多返回 482 个节点（跳数≠米制半径，`correct=0`，只作对照） |
| E9 | 日记全文检索：线性 vs bigram 倒排 | 1 万篇：常见词倒排 18.30 ms vs 线性 14.21 ms（**0.8×，候选过多时不占优**）；稀有词 12.37→1.86 ms（6.7×）；无命中 13.47→0.021 ms（**651.3×**）；建索引约 600 ms、估算内存 11.81 MB；真实 24 篇/1000 篇加速约 3.4–250.8×；结果集合全部一致 |
| E10 | 压缩：无压缩 / Huffman / LZSS | 真实 24 篇：Huffman 3,474 B（1.278×，78.2%），LZSS 4,697 B（膨胀）；1MB 长文 LZSS 1.772× 优于 Huffman 1.395×；随机 256KB Huffman 回退原文（+5B 头）；Huffman Base64 后 4,656 B（>原文 4,440 B） |
| E11 | 多用户并发：1/10/50 只读 | 吞吐 6.2k→37.5k→53.5k ops/s（50 用户约 **8.6×**）；平均延迟 0.148/0.171/0.139 ms，p95 0.606/0.652/0.639 ms；单独运行工作集约 221.5 MB（+0.1 MB）；失败 0 |

**实验结论要点**：
- 排序/堆/哈希/Trie 等结构把典型操作从毫秒降到微秒：top-K 49×、哈希精确查找约 350×、堆 Dijkstra 42–73×；但**没有 universally 更快的结构**——E9 常见词倒排因候选接近全量而反慢于线性，倒排只对“选择性查询”占优；
- 时变/多交通以少量状态/时间片开销换取可行性与精度（32 片误差 1.6%）；TSP 四算法按规模分工（小规模精确、大规模近似）；
- 压缩要区分“算法压缩率”“Base64 存储”“逐篇 vs 长流”：逐篇短文本 Huffman 更优，长流 LZSS 更优；Base64 会吃掉短文本压缩收益；
- 只读并发下共享服务扩展良好（50 线程 p95 0.639 ms、0 失败），写路径需要另行串行化；内存由共享数据主导，不随用户数线性增长。

### 6.4 已知问题（详见 README 第 10 条）

- 日记全文为短语子串匹配（不切词/不相关度排序）；评分无“一人一评”；推荐只用 tags；
- 逐篇短日记 Huffman+Base64 净存储不降（3,474→4,656 B）；`diaries.csv` 仍同时保存正文，`comp` 更像“存档/校验”；
- E9 万篇常见词倒排 0.8×；F12/F14 日记排序/推荐及日记索引去重已改用自研堆/top-K（D27），生产 `src/` 无 `std::sort`；
- AIGC 外部模型未真实调用（无 key），仅本地兜底 + mock 验证；动画不导出视频，视频媒体只存路径；
- 小助手为本地语义解析，不是 LLM；支持常见句式/别名/类别/推荐，不支持复杂多轮追问或模糊指代；
- E11 未测写路径；F8 同一时间片矩阵；离线静态数据/无真实实时交通。
- 建筑口径：2026-12-22 起采用“具名建筑 POI + `kind=4` 无名真实建筑面域”；若老师要求只数“有名建筑 POI”，需回退/重新确认（见 D30）。

---

## 7 评价和改进意见

### 7.1 与同类产品对比

| 维度 | 高德/百度地图 | 小红书/马蜂窝 | 行迹 TrailWise |
| --- | --- | --- | --- |
| 场景数据 | 全国 POI/实时路况 | 用户内容/攻略 | 210 个真实 OSM 场景，本地离线可跑 |
| 路线 | 成熟多方式/实时 | 弱 | 步行/自行车/电瓶车/混合 + 96 时间片 + 多点 TSP |
| 推荐 | 通用推荐 | 内容推荐 | 兴趣位图 ∩ 类别 + 评分/热度 Top-K + 动态热度 |
| 日记 | 少量 | 强 | 标题哈希/全文倒排/三种排序/Huffman/兴趣推荐 |
| AIGC | 有 | 有 | 可配置外部接口 + 本地 Qt 动画兜底（无 key 可演示） |
| 规模/工程 | 亿级 | 亿级 | 210 场景/约 106 万节点，课程规模；自研核心数据结构 |

差异化：把**真实路网上的时变多交通路线/TSP** 与**日记检索/压缩/AIGC** 放在同一个可离线运行的课程系统中；适合教学演示与验收，不具备商业地图的实时数据/规模。

### 7.2 优点

- 数据真实、可复现、可体检；210 张独立真实 OSM 地图、真实建筑/路网。
- 核心数据结构自研并有对拍/边界测试；算法不是“调库”（D27 去 `std::sort`；D44 补 A\*/Kruskal/KMP 并去 TSP 的 `next_permutation/reverse` 库调用）。
- 时变/多交通/TSP 有完整实现、界面与可复现实验；E1–E11 全部入库（同机重跑），并附验收走查与提交包脚本。
- 日记模块覆盖查找/全文/排序/压缩/推荐/权限/AIGC，且有真实种子数据与截图；UI 完整可用。
- 对失败/边界有处理：登录锁定、Huffman 单符号/二进制、AIGC 回退、CSV 转义、权限校验。

### 7.3 不足与改进

1. **实时性**：拥挤度是生成的日曲线，不接实时交通/天气；可接入真实路况或按用户行为更新。
2. **F8 时变闭环**：当前同一出发片矩阵；可按访问顺序逐腿推进时间片，得到更真实闭环。
3. **日记检索**：bigram 倒排是子串匹配，不切词/不相关度排序；且在 1 万篇常见词上候选接近全量、倒排反而略慢（E9 0.7×）；可加中文分词/TF-IDF、按热度分块早停、高频词走线性或有序归并求交（有序归并候选优化在本地备份分支，需同机重跑后再合入；见 D26）。
4. **压缩存储**：逐篇 Huffman+Base64 对短文本不省字节（3,474→4,656 B）；可改二进制文件、整库 LZSS 归档或“只存 comp、不存 text”的存储布局。
5. **并发与持久化**：只读并发好；写路径全量重写 CSV、无锁；可改 SQLite/日志式存储 + 分片锁/事务。
6. **AIGC**：真实外部模型需 key；可补多模型对比、缓存、失败重试、导出 MP4/GIF；视频媒体未参与动画。
7. **推荐与自研合规**：目前按 tags/热度/评分，可加协同过滤/路线偏好/时间上下文；评价可加“一人一评”；F12/F14 日记排序/推荐与索引去重已改用自研堆/top-K（D27），生产 `src/` 无 `std::sort`。
8. **实验**：E1–E11 已补齐；E9 常见词、E10 Base64、E11 写路径仍有优化空间；实验多为单机单次，可补重复/置信区间与更大规模数据。

---

## 8 用户使用说明

（详细图文版见 [`docs/用户手册.md`](../用户手册.md)；本节为报告内简版。）

### 8.1 安装与启动

- 直接运行：`dist\travel.exe`（同目录 `data/` 与 Qt DLL 已打包；Windows 11）。加载后先显示“大地图 · 全国景点连通”，点入口→「进入景点」进入内部真实地图。
- 源码构建：Qt 6.11.1 mingw_64 + MinGW 13.1 + CMake/Ninja；`cmake -S . -B build -G Ninja && cmake --build build -j 8`；测试 `build\test_core.exe`。
- 演示账号：`闭君耀 / TrailWise@2026`（admin）；其他账号见 `docs/测试账号.md`；也可注册新账号。

### 8.2 基本操作

1. **切场景**：启动先显示大地图（210 个入口，默认视野北京主体）；点入口→「进入景点」→内部真实地图；左上角场景名（210 个内部场景 + 大地图，可搜索）；地图可拖拽/滚轮缩放。
2. **搜索/推荐/周边**：顶部搜索框（空格多关键字）；类别 chip；排序按钮；推荐（勾选兴趣）；点 POI 看详情，点“到这里”/“周边”。
3. **路线**：路线卡切换步行/自行车/电瓶车/混合、出发时段（96 片）；看里程/时间/拥挤度/分段；多点模式选 2–8 个目标→算法/方式/时段→“规划闭环”。
4. **日记**：顶部“日记”；搜索（全文/标题精确）、排序、推荐、我的日记；点条目看详情/评分/压缩信息/解压校验/生成动画；写日记/编辑/删除（本人或 admin）；压缩存档。
5. **AIGC**：日记详情→生成旅游动画；暂停/重播/关闭；无 key 自动本地动画；配置 `TRAILWISE_AIGC_ENDPOINT/KEY/MODEL` 走外部字幕。
6. **小助手**：顶部「小助手」→ 输入 `上午10点步行去颐和园佛香阁` →「帮我规划」→ 核对结果 →「在地图上打开这条路线」；多目标会自动走多点闭环。
7. **登录**：左上角账号 chip → 登录/注册/退出；登录后推荐取用户兴趣、可写日记/评分。

### 8.3 常见问题

- **打不开/缺 DLL**：用 `dist\travel.exe`（不要单独拷 exe）；或把 Qt 6.11.1 `bin` 与 MinGW `bin` 加入 PATH。
- **大地图看不到内部设施 / 推荐为空**：大地图只列 210 个景点入口，用于入口连通；点入口→「进入景点」后再搜索/推荐/周边。
- **日记不能编辑/删除**：只能操作自己的日记；admin 可管理全部；未登录先登录。
- **AIGC 是本地还是外部**：状态栏会显示“本地兜底 · Qt 动画”或“外部模型 xxx”；无 key 默认本地。
- **数据重建**：`python tools/make_diaries.py`（保留未改正文的 comp）、`python tools/check_scenes.py`；210 场景重建见 README。
- **截图/演示**：`--shot out.png --scene 1 --route-poi 6 --mode 3 --depart 40`；日记/动画参数见 README 调试开关。

---

## 附：待补清单（提交前）

- [x] E1–E11 实验入库并汇总（`docs/experiments/`，同机 i5-11400H 重跑）
- [x] 报告 8 章草稿（本文）、用户手册、小论文草稿、周报、可用性测试模板
- [ ] 报告套用学校模板为 `report.doc`；补封面/页码/目录/格式与真实姓名
- [ ] 小论文排成 ≥2 页 A4 并定稿
- [ ] 5 位同学可用性测试记录与问题修复（`docs/可用性测试.md`）
- [ ] `用户手册` 定稿 + 提交包（`tools/package_submission.ps1`；report.doc / run.exe / source_code / document）
- [x] F12/F14/索引去重改用自研堆/top-K（D27；生产 `src/` 无 `std::sort`）
- [x] 提高项：行迹小助手（本地一句话语义解析 → 单点路线/多点 TSP 闭环；`AssistantDialog` + `AiAssistant`，`test_core` 1671 通过）
- [ ] 最终回归：test_core、check_scenes、3 条固定演示流程、截图
