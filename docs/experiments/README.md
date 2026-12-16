# 对比实验索引（E4–E7）

> 计划书表 5-2 中路线线（闭）负责的 4 组实验。实验程序：`tests/bench/bench_core.cpp`（CMake 目标 `bench_core`）；
> 一键复现：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1`。
> 原始数据字段遵循 [_template.csv](_template.csv)：`exp,algorithm,dataset,n,seed,ms,mem_mb,correct,note`。

| 编号 | 主题 | 报告 | 原始数据 |
| --- | --- | --- | --- |
| E4 | Dijkstra：线性选择 vs 二叉堆 | [E4.md](E4.md) | [E4.csv](E4.csv) |
| E5 | 时变 Dijkstra：时间片 8/16/32/96 | [E5.md](E5.md) | [E5.csv](E5.csv) |
| E6 | 多交通状态扩展：V vs 3V | [E6.md](E6.md) | [E6.csv](E6.csv) |
| E7 | TSP 四算法：规模–耗时–gap | [E7.md](E7.md) | [E7.csv](E7.csv) |

复现命令（任选其一）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1 E5
.\build\bench_core.exe data docs\experiments E7
```

复现环境：Windows 11、MinGW g++ 13.1、`-O2`（CMake 默认构建类型）、AMD Ryzen 7 8845H。
绝对毫秒数会随机器负载波动约 10–20%，结论看相对关系。
