# 210 张独立地图 · 工作分配表

> 2026-12-21 生效。**每人 70 个场景，ID 不交叉**：闭 001–070、石 071–140、王 141–210。
> 存图/目录/分支/QA 的硬规则见 [`maps/README.md`](../maps/README.md)；冲突纪律见 [`docs/三方AI约束守则.md`](../docs/三方AI约束守则.md) v1.1。

## 1. 分配总览

| 人 | 代号 | ID 范围 | 数量 | 分支 | 工作表 | 存图目录 |
| --- | --- | --- | ---: | --- | --- | --- |
| 闭君耀 | `bi` | 001–070 | 70 | `feat/maps-bi` | `work/assign_bi.csv` | `maps/bi/` |
| 石同学 | `shi` | 071–140 | 70 | `feat/maps-shi` | `work/assign_shi.csv` | `maps/shi/` |
| 王同学 | `wang` | 141–210 | 70 | `feat/maps-wang` | `work/assign_wang.csv` | `maps/wang/` |

- 210 个场景名来自 `tools/scene_names_start.csv`（105 景区 + 105 校园，无重复）；ID 与当前 `data/scenes.csv` 一致（已核对：闭 1–70、石 71–140、王 141–210）。
- 总表：`work/scene_work_210.csv`（只读，集成人维护）；人员映射：`work/owners.csv`；一份 `tools/make_work_assign.py` 可重新生成空白表。
- **现有 7 套模板**（北京邮电大学(西土城校区)、颐和园、圆明园、天坛公园、清华大学、奥林匹克森林公园、北海公园）已在工作表中标为“已有底图待归档”，对应 owner 直接归档并验收，不必重抓；其余 203 个需要新抓。

## 2. 工作表怎么用

1. 打开自己的 `work/assign_<代号>.csv`，只改自己的表。
2. 先填 `bbox_s/bbox_w/bbox_n/bbox_e`（南、西、北、东，纬度/经度）、`start_lat/start_lon`（起点，放在主路/步道上）、`view_s/w/n/e`（初始视野，可先留空由 bbox 推导）。
3. 抓 OSM → 处理成 5 个 CSV + `meta.json`（格式见 `maps/_meta_template.json`）→ 填 `qa`。
   **2026-12-22 起建筑口径**：具名建筑 POI + `areas.csv` 中 `kind=4` 的无名真实建筑面域（互斥、不重复计），见 `maps/README.md` 第 4 节与 `docs/decision-log.md` D30。
4. 状态列：`TODO` → `WIP` → `待验收` → `通过`；不达标写 `需补`/`失败` 并在 `notes` 说明。
5. 每 10 张 / 每周五在群里报进度；集成人把汇总状态写回总表。

## 3. 先试点，再批量（重要）

不要一上来抓 70 个。**每人先做 2 个试点**（1 景区 + 1 校园，建议从已有 7 套之外的场景选），按 `maps/README.md` 走完整流程（抓取 → CSV → meta → QA → 目录），12/23 前交集成人抽检。
试点通过后（达标率、格式、QA 口径确认）再批量 70 个；若试点发现某类区域大面积不达标，立即调整换点策略，避免 210 个白抓。

## 4. 时间表（向 01/10 收口）

| 日期 | 里程碑 | 负责人 |
| --- | --- | --- |
| 12/21 | 分配表、存图规则、目录/模板就绪（本次） | 闭 |
| 12/23 | 每人 2 个试点跑通并抽检 | 闭/石/王 |
| 12/25 | 每人 70 个 bbox/start/view 填完；开始批量抓取 | 石/王/闭 |
| 12/28 | 每人 70 张处理完 + QA，开 PR | 石/王/闭 |
| 12/30 | 合并 210 张 → 新 `data/`，`check_scenes` PASS | 闭 |
| 01/03 | `test_core`、界面/实验/README/报告数字同步 | 全员 |
| 01/10 | 最终回归、报告模板、提交包 | 闭 |

> 现实提醒：现有 7 套是特意挑过的；新选区域可能设施不足/不达标。**12/25 若单人通过数 < 40/70，需要立即缩减验收门槛或换点/加人**，不要拖到最后一周。

## 5. 避免冲突的 8 条硬规则（摘要，详见 `maps/README.md`）

1. **只写自己的目录**：`maps/<代号>/**` + `work/assign_<代号>.csv`；不碰别人目录。
2. **共享文件只读**：`data/**`、`data_templates/**`、`tools/*`、总表、README、`docs/**` 由集成人改；要改先 PR/群里说。
3. **一图一目录**：`maps/<代号>/<id>/`；`sceneId` 固定为 id；不复制/改名别人的图。
4. **原始 OSM 不入库**：放 `D:\dev\map_cache\<代号>\<id>.json`（已 gitignore）；只提交处理后的 CSV/meta/qa。
5. **分支 + PR**：`feat/maps-<代号>`；每个工作段（≤2 小时）push 一次；不直接推 `main`。
6. **截图不抢名**：预览/截图放 `docs/shot_maps/<代号>/<id>.png`；不覆盖已有 `docs/shot_*.png`。
7. **发现冲突就停**：别人改了自己的目录、或自己需要改共享文件 → 停、群里说、按守则 11.2 报告。
8. **合并前不动 `data/`**：`tools/merge_maps.py` 由集成人补；210 张齐了再一次性生成新 `data/`，现有可运行版本不受影响。

## 6. 文件清单

- `work/owners.csv`：三人代号/ID 范围/分支/目录映射。
- `work/assign_bi.csv` / `assign_shi.csv` / `assign_wang.csv`：每人 70 行工作表（含 bbox/start/view/heat/rating/status/notes）。
- `work/scene_work_210.csv`：210 行总表（只读）。
- `maps/README.md`、`maps/_meta_template.json`：存图规则与单图元数据模板。
- `tools/make_work_assign.py`：重新生成空白工作表（不改已有进度）。
