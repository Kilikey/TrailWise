# 210 张独立真实地图 · 存图与提交规则

> 目标：一图一景。每人 70 个场景，ID 不交叉；各自只写自己的目录，**不碰别人的目录、不直接改 `data/`**。
> 工作分配表：`work/assign_{bi,shi,wang}.csv`；总表：`work/scene_work_210.csv`；人员/分支映射：`work/owners.csv`。

## 1. 目录与归属（先记这个）

| 人 | 代号 | 场景 ID | 工作分支 | 只允许写 |
| --- | --- | --- | --- | --- |
| 闭君耀 | `bi` | 001–070 | `feat/maps-bi` | `maps/bi/**`、`work/assign_bi.csv` |
| 石同学 | `shi` | 071–140 | `feat/maps-shi` | `maps/shi/**`、`work/assign_shi.csv` |
| 王同学 | `wang` | 141–210 | `feat/maps-wang` | `maps/wang/**`、`work/assign_wang.csv` |

**共享只读**（只有集成人/闭改）：`data/**`、`data_templates/**`、`tools/*`、`work/scene_work_210.csv`、`work/owners.csv`、`maps/README.md`、`README.md`、`docs/**`。
要改共享文件 → 先开 PR/群里说，由集成人合并；不要"顺手"改。

## 2. 每张图存哪里

```
maps/<owner>/<id>/
├── nodes.csv        # id,sceneId,x,y,kind（节点 id 场景内唯一，从 1 起）
├── edges.csv        # sceneId,from,to,len,v0,cong,vehMask,roadType
├── poi.csv          # id,sceneId,name,cat,x,y,heat,rating,tags,nodeId,w,h
├── areas.csv        # sceneId,kind,x1,y1,x2,y2,…
├── footprints.csv   # poiId,x1,y1,x2,y2,…
├── meta.json        # 场景元数据 + QA 摘要（见 maps/_meta_template.json）
└── qa.md            # 可选：体检输出/人工检查记录（推荐）
```

- 例：颐和园 = `maps/bi/001/`；天坛公园 = `maps/shi/071/`；北海公园 = `maps/wang/141/`。
- `sceneId` 一律写本场景 `id`（3 位补零路径里的数字）；`from/to`、`nodeId`、`poiId` 都引用本目录内 `nodes.csv`/`poi.csv` 的本地 id。
- 现有 7 套模板（北京邮电大学(西土城校区)、颐和园、圆明园、天坛公园、清华大学、奥林匹克森林公园、北海公园）已在分配表中标为“已有底图待归档”：对应 owner 把它们按本格式归档到自己的 `<id>/` 并过 QA，不必重抓。
- 不允许把别人的场景复制/改名；一个 ID 固定一个名字，换点保留 ID 并在 notes 说明。

## 3. "存图"的三种文件

1. **原始 OSM（不入库）**：放 `D:\dev\map_cache\<owner>\<id>.json`（或本地 PBF 切片缓存），已在 `.gitignore` 忽略。
   `meta.json` 记录 `bbox`、`start`、`source`、`fetchedAt`，保证可复现；不要把几百 MB 原始 JSON 提交进 Git。
2. **处理后的地图 CSV（入库）**：`maps/<owner>/<id>/{nodes,edges,poi,areas,footprints}.csv`，总量预计 100–150 MB，分目录提交，禁止单文件超过 50 MB。
3. **预览图/截图（可选）**：需要时放 `docs/shot_maps/<owner>/<id>.png`（1600×1000 左右，`--shot` 生成）；同一 ID 固定同名。
   不要覆盖现有 `docs/shot_*.png`（报告用图由集成人维护）；不要一次提交 210 张大图，只提交筛选后的样例。

## 4. 每张图必须过的 QA（写入 `meta.json.qa` 与 `qa.md`）

- **建筑 ≥ 20**：具名建筑 POI（`footprints.csv`）+ `areas.csv` 中 `kind=4` 的无名真实建筑面域（生成器里两者互斥、不重复计；2026-12-22 集成人确认的新口径，见 `docs/decision-log.md` D30）；
  设施 ≥ 50 且设施种类 ≥ 10、有向边 ≥ 200（与 `tools/check_scenes.py` 同口径）；
- 起点在**主强连通分量**内（`startScc=true`），起点到 POI 可达率尽量 ≥ 95%（记录 `reachablePois/totalPois`）；
- 无空/重复节点、无越界边、无重复 POI 名；CSV UTF-8、表头与模板一致；
- `meta.json` 字段齐全（id/name/type/owner/bbox/start/startNode/heat/rating/source/fetchedAt/qa）。
- `qa` 字段：`buildings`（总数）、`buildings_named`、`buildingAreas`（无名 kind=4）、`facilities`、`facilityTypes`、`edges`、`startScc`、`reachablePois`、`totalPois`。
- 不达标先自己修（补设施/换点/调整起点），不要带病提交；确实修不了在 `notes` 写“换点/失败”，由集成人决定。

## 5. 分支、提交、合并（防冲突）

- 每人只在自己分支 `feat/maps-<owner>` 上工作；**每个工作段（≤2 小时）push 一次**。
- 只 commit：`maps/<owner>/**`、`work/assign_<owner>.csv`。不要 commit 别人的目录、`data/`、原始 OSM 缓存。
- 提交信息：`maps(<owner>): <id> <场景名> 入库/修复`；一次提交只做 1 张或一小批同状态场景。
- 推分支后开 PR（标题 `maps(<owner>): 70 张独立地图`）；由闭/集成人合并；**不直接推 main**。
- 合并冲突/发现别人动了自己的目录：立刻停，按 `docs/三方AI约束守则.md` v1.1 报告，不覆盖。
- 每完成 10 张，在群里报一次进度（ID 范围 + 通过数）；每周五由集成人汇总到 `work/scene_work_210.csv`。

## 6. 集成人合并流程（闭）

1. 收齐三人的 `maps/**` 与 `work/assign_*.csv`；检查 ID 唯一、210 个目录齐全、无跨目录改动。
2. 运行 `tools/merge_maps.py`（待补）从 `maps/` 生成新的 `data/`：分配全局节点 id、校验 `startNode` SCC、生成 `scenes.csv`/`congestion.csv` 等。
3. 跑 `python tools/check_scenes.py`（210 场景 PASS）与 `build/test_core.exe`（当前 1456 项），再更新 README/报告/截图/实验数字。
4. **在 merge 完成前，现有 `data/` 仍保持 7 模板版本，不影响当前可运行状态。**
