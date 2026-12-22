# 独立地图总进度（2026-12-22 完成，新数据已合并进 data/）

> **210/210 通过/归档**；`tools/merge_maps.py` → 新 `data/`；`check_scenes.py` 总体 PASS；`test_core` 1614 PASS；E1–E11 已重跑。

| owner | 已生成 | 通过/归档 | 需补 | TODO |
| --- | ---: | ---: | ---: | ---: |
| 闭 | 70/70 | 70 | 0 | 0 |
| 王 | 70/70 | 70 | 0 | 0 |
| 石 | 70/70 | 70 | 0 | 0 |
| **合计** | **210** | **210** | **0** | **0** |

## 新 data 规模（210 张独立地图）

- 节点 1,056,667；有向边 2,115,014；POI 28,578；面域 69,033；建筑轮廓 7,583（合并时剔除 41 条孤立 footprint）
- CSV 约 126 MB（含 media 约 128 MB）；`congestion.csv` 60,480 行；`diaries.csv` 24 行；`users.csv` 12 行
- 无重复 bbox；经 `tools/merge_maps.py` 全局化 id；`tools/build_congestion.py` 重算拥挤度

## 关键记录

- PR #5 已合并（merge `249505d`）：石 70/70 收尾，104–140 等 33 张校园 + 需补修复 + 去重
- 建筑口径 D30；4 张换点 D32（29 莲花池/31 海淀/34 国际雕塑/66 北外）；王 PR #3/#4 D34/D35；石收尾 D33；新数据合并 D36
- `docs/experiments/E*.csv` 已用新数据重跑；报告 6.3 已更新；E*.md 文字注明旧数、以 CSV/报告为准
- 旧 `data/` 备份在 `数据结构/map_cache/data_before_independent/`；`data_templates/` 保留 7 套模板作对照
