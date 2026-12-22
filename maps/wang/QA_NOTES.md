# 王（141–210）地图 QA / 状态说明（新建筑口径）

- 分支：`feat/maps-wang`；已 rebase 到最新 `main`（含 D30 新建筑口径与 `tools/recompute_map_qa.py`）。
- 70 个 ID（141–210）均有 `maps/wang/<id>/`（5 个 CSV + `meta.json` + `qa.md`），无 Geocode/抓取失败。
- 按 **2026-12-22 新口径**重算：建筑 = 具名建筑 POI（`footprints.csv`）+ `areas.csv` 中 `kind=4` 的无名真实建筑面域；
  - **70 / 70 通过**
  - 其中 3 张为现有模板归档：141 北海公园、142 圆明园、178 北京邮电大学(西土城校区)，归档 QA 已确认通过；
  - `meta.json.qa` 已写入 `buildings`、`buildings_named`、`buildingAreas` 等字段，`qa.md` 与 `work/assign_wang.csv` 已同步。
- 168 石林峡在进一步扩大 bbox 后也达到 `bld 38/20`，原先唯一不通过的点已补上。

## 起点可达率备注

`maps/README.md` 要求“尽量 ≥95%”（非硬性通过条件）。本轮扩 bbox 后重点检查了此前偏低的几张：

- 152 古塔公园：100/102（98.0%）
- 153 东风公园：87/91（95.6%）
- 183 北京电影学院：357/365（97.8%）

仍低于 95% 的通过图共 18 张，最低的是 **198 中国农业大学(西校区) 61/98（62.2%）**；其余在 83%–95% 之间。198 的起点在节点数的主强连通分量内（`startScc=true`），但部分 POI 位于其他路网分量，无法通过换起点提升到 95% 以上，已在 `work/assign_wang.csv` 的 notes 中记录 `reach 61/98`。其余低于 95% 的图已保留同样记录，供集成人决定是否逐个调起点/补路。

## 数据体量提醒

前几轮为凑够具名建筑做过扩 bbox（1–4 轮）；改用新口径后这些图都已通过，但仍保留了扩后的数据。当前：

- `maps/wang` 总计约 **82 MB**、约 **1.51M 条边**；
- 最大单图为 170 百花山（约 37.6 MB、731,840 条边），其次 167 金海湖约 10 万条边。

若集成人希望减小体积，可以回退到较早提交（首轮 `2b4fd76` 前后）的较小 bbox 版本，再按新口径重算；但当前分支的 70 张在新口径下已全部通过。需要时我可以按集成人的口径做裁剪。

## 操作记录

- 抓取/扩 bbox：本地脚本调用 `tools/fetch_work_maps.py`、`tools/fetch_osm.py`；未改共享工具。
- 重算：`python tools/recompute_map_qa.py --owner wang`（本轮重算后 69 张通过，168 再扩 bbox 后补到 70/70）。
- 只改 `maps/wang/**` 与 `work/assign_wang.csv`；原始 OSM JSON 在 `D:\dev\map_cache\wang`，不入库。
