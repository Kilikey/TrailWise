# 对比实验索引（E1–E11）

> 计划书表 5-2 的 11 组对比实验。实验程序：`tests/bench/bench_core.cpp`（CMake 目标 `bench_core`，无 Qt、链接 `ds_core`）；
> 一键复现：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1`（不传参数跑全部；传 `E1`…`E11` 只跑一组）。

> **2026-12-22 新数据说明**：独立地图版 `data/`（1,056,667 节点 / 2,115,014 边 / 28,578 POI）合并后，E1–E11 已全部重跑，`E*.csv` 是新结果；报告 6.3 已按新 CSV 更新。E*.md 正文仍是旧 7 模板数据时的文字与数字，**以 CSV 和报告 6.3 为准**。
> 原始数据字段遵循 [_template.csv](_template.csv)：`exp,algorithm,dataset,n,seed,ms,mem_mb,correct,note`。

| 编号 | 主题 | 报告 | 原始数据 |
| --- | --- | --- | --- |
| E1 | 排序：冒泡 / 插入 / 快排 / 归并 / 堆排 / std::sort | [E1.md](E1.md) | [E1.csv](E1.csv) |
| E2 | top-K：全排序 vs 小顶堆 | [E2.md](E2.md) | [E2.csv](E2.csv) |
| E3 | 名称查找：顺序 / 二分 / 哈希 / Trie / bigram 倒排 | [E3.md](E3.md) | [E3.csv](E3.csv) |
| E4 | Dijkstra：线性选择 vs 二叉堆 | [E4.md](E4.md) | [E4.csv](E4.csv) |
| E5 | 时变 Dijkstra：时间片 8 / 16 / 32 / 96 | [E5.md](E5.md) | [E5.csv](E5.csv) |
| E6 | 多交通状态扩展：V vs 3V | [E6.md](E6.md) | [E6.csv](E6.csv) |
| E7 | TSP 四算法：规模–耗时–gap | [E7.md](E7.md) | [E7.csv](E7.csv) |
| E8 | 范围查询：BFS / 截断 Dijkstra / 全图 Dijkstra | [E8.md](E8.md) | [E8.csv](E8.csv) |
| E9 | 日记全文检索：线性扫描 vs bigram 倒排 | [E9.md](E9.md) | [E9.csv](E9.csv) |
| E10 | 压缩：无压缩 / Huffman / LZSS | [E10.md](E10.md) | [E10.csv](E10.csv) |
| E11 | 多用户并发：1 / 10 / 50 用户读操作 | [E11.md](E11.md) | [E11.csv](E11.csv) |

## 复现

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1 E5
.\build\bench_core.exe data docs\experiments E7
```

`run_experiments.ps1` 会自动探测 `D:\Qt` 或 `D:\Qtc` 下的 Qt 6.11.1 + MinGW 13.1；`bench_core.exe` 运行时仍需 MinGW 运行库在 `PATH`（脚本已处理）。

## 环境与口径

- 环境：Windows 11、Intel Core i5-11400H（6C/12T）、MinGW-w64 GCC 13.1、CMake Release（`-O3 -DNDEBUG`）。
- 绝对毫秒数会随机器负载波动约 10–20%，结论看相对关系；每份报告都写了数据规模、随机种子、是否包含输入复制/校验。
- E4–E7 本轮也按当前机器重跑并刷新了 CSV 与报告；旧报告中另一台机器的绝对耗时已被替换。
- E8 的 BFS 是**按跳数**的范围遍历，不是米制半径，CSV 中 `correct=0` 并带 `extra_nodes`/`includes_all`；它只作对照，不进入生产。
- E3/E9 的 `mem_mb` 是按结构布局估算的索引额外内存（`mem_estimated=1`），不是进程工作集；E11 的 `mem_mb` 是进程工作集（MB）。
- E10 的 `ms` 列是压缩耗时，`note` 里另有 `decompress_ms`、`raw`、`packed`、`ratio`、`base64`。
