# 数据结构课程算法对照（TrailWise 实际代码口径）

> 目的：按老师给的全部课件/作业，找“和本系统有关、并且真的在代码里用到”的课堂知识；
> 报告只写实际落地并有调用/测试证据的部分。**不把没写的算法写成自己写的**。
> 材料：第一章绪论、第二/三/四/五/六/七/九/十章/十一章讲义与作业，以及《数据结构大作业》要求。

## 1. 作业硬要求（从《数据结构大作业》摘）

- 核心算法必须基于自己设计的数据结构、自己编程实现，是考查重点；
- 推荐/查询/周边/日记排序要考虑 Top-K 与动态变化；
- 单目标路线、多点闭环路线、距离/时间/混合交通策略都要有；
- 查询不能直接用 `O(n)` 线性扫描作主路径；
- 需要比较多种算法的性能和效果；
- 旅游日记要支持检索、排序、压缩存储，AIGC 生成旅游动画。

## 2. 课堂知识点 → 项目真实落点

| 课程知识点 | 课程里的典型算法/结构 | 项目落点（实际代码） | 状态/证据 |
| --- | --- | --- | --- |
| 线性表、顺序存储 | 顺序表、动态数组 | `include/core/Vector.h`；道路图的 `Graph` 用 `head/next/to` 邻接数组 | 生产使用；不是 `std::vector` 做核心容器 |
| 栈与队列 | 栈、循环队列、括号匹配/表达式 | 无独立的栈/队列业务模块；分支限界的递归 DFS 用调用栈 | **未作为核心功能应用，报告不要单独声称** |
| 串、模式匹配 | 朴素匹配、KMP、BM、Trie、AC | `PrefixTrie`、`SceneIndex` 的 exact/unigram/bigram 倒排；候选复核用新补的 **自写 KMP**（`include/algo/Kmp.h` → `SceneIndex::contains`） | Trie + KMP 都是自写并生产用；BM/AC 未落地 |
| 数组、广义表 | 顺序表、稀疏矩阵/广义表 | `Vector`、面域 `Area` 的坐标数组 | `Area` 只是文件旋转字段，不建议说成广义表 |
| 树和二叉树 | 二叉树、遍历、Huffman | `Huffman.cpp` 构建自适应/静态 Huffman 树并做 DFS 编解码；`PrefixTrie` 是前缀树 | 生产使用；`testHuffman`、E10；AVL/B 树未做 |
| 图 | 邻接表、DFS/BFS、Dijkstra、Floyd | `Graph` 邻接表；`Dijkstra.h` 二叉堆 Dijkstra；`TimeRoute.h` 时变 Dijkstra + `(顶点,方式)` 状态图；`TopK`/`Dijkstra` 用自写 `Heap` | 生产使用；`testDijkstra`/`testTimeRoute`、E4–E7 |
| 图的最小生成树 | Prim、Kruskal | **新增** `include/algo/Kruskal.h`（自写并查集+自写小顶堆）；`AppService::buildWorldScene()` 用它把 210 个入口连成大地图 | 生产使用；`testKruskal`、世界图 210 节点 / 418 有向边连通 |
| 图的应用 | 拓扑排序、关键路径、Floyd | 项目功能不涉及；没有在报告里声称 | 未实现 |
| 最短路径 | Dijkstra、A* | `Dijkstra.h`；**新增** `include/algo/AStar.h`；`AppService::route(..., byTime=false)` 走 A*（静态距离路线），有时间/混合仍走 Dijkstra | 生产使用；`testAStar` 与 Dijkstra 对拍 12 个真实场景目的点，0 差异 |
| 查找 | 顺序、折半、BST、AVL、B/B+树、哈希表、Trie | `StrMap` 链式哈希表、`Bitmap`、`PrefixTrie`、bigram 倒排；`SceneIndex` 名称/类别/多关键字查询 | 生产使用；E3；AVL/B/B+ 未做 |
| 排序 | 插入、希尔、冒泡、快排、选择、堆排、归并、基数 | `TopK.h` 自写小顶堆；`AppService::sortDiaryIds` 堆排序；`AiAssistant::sortCandidates` 自写插入排序；E1 基准还写了冒泡/插入/快排/归并/堆排并与 `std::sort` 对拍 | 生产用堆/top-K/插入；E1 的其它排序只在基准程序，报告要如实区分 |
| 外部排序 | 多路归并、败者树、置换-选择、最佳归并树 | 未使用（数据量可一次装入内存） | 不声称 |
| 动态规划/分支限界 | 状态压缩 DP、分支限界、回溯 | `Tsp.h`：全排列、Held-Karp、分支限界、最近邻+2-opt；`tour` 都会调用；排列的下一个字典序和区间反转也是手写辅助，不借 `<algorithm>` | 生产使用；`testTsp`、E7 |
| 字符串/内容检索 | bigram 倒排、哈希 | `DiaryIndex` 标题哈希+字节 bigram 倒排；`SceneIndex` 同类；`testDiaryIndex`/E9 | 生产使用 |
| 无损压缩 | Huffman、Base64 | `Huffman.cpp` 自适应/静态 Huffman，`comp` 字段 Base64；`testHuffman`/E10 | 生产使用 |
| 复杂度和动态 Top-K | 小顶堆 O(n log K)，不全排序 | `TopK.h` 用于推荐、搜索 Top-10、日记推荐；E2 | 生产使用；E2 对比全排序 |

## 3. 缺口与真实边界

1. **A\***：课件里没有明确出现（可能是老师口头点名）；原先代码没有。已补 `include/algo/AStar.h`，
   只在 `AppService::route` 的 `byTime=false` 分支使用；启发式取 `0.85 × 直线距离`，
   依据是实测本地地图边长最小约为直线距离的 0.894 倍。`testAStar` 对拍 12 对真实点到点路线全部一致。
2. **KMP/BM/AC**：二次复核时把 `SceneIndex::contains` 从 `std::string::find` 改成自写 KMP（`Kmp.h`，`testKmp`）；BM/AC 没有业务需求，未实现也不声称。
3. **AVL/B/B+树、外部排序、拓扑/关键路径/Floyd**：项目没有对应业务，不要写进“我们实现了”的段落。
4. **E1 的部分排序**：冒泡/快排/归并等在 `tests/bench/bench_core.cpp`，不是生产核心路径；
   报告应写“对比实验里自写并由 E1 数据作证”，不能写成“系统运行时使用”。
5. **I/O 处的标准库**：CSV 拆分还用了 `std::vector` 和 `std::string`，属读文件辅助；
   核心路径用自写 `Vector/Heap/StrMap/Graph/Trie/Bitmap/Huffman`。如实注明即可。
6. **AIGC/LLM**：不是数据结构课程核心算法；`AiAssistant.cpp` 的查询理解是业务功能，不能冒充课程算法。

### 3.1 二次复核发现并修复（2026-12-28）

- `Tsp.h` 原来用 `std::next_permutation` 做全排列、用 `std::reverse` 做 2-opt 反转；虽然求解器本身是自写，但按“核心算法全部手写”的严格口径仍有标准库算法调用。已换成 `tsp_detail::nextPermutation` / `reverseRange`，`testTsp` 仍全过。
- `SceneIndex::contains` 原来用 `std::string::find` 做候选复核；已换成 `ds::kmpContains`（`include/algo/Kmp.h`），`testKmp` 覆盖边界/中文/重复模式。
- `tools/merge_maps.py` 现在会一并生成/应用 `world_origins.csv`，防止重跑数据合并后大地图入口数据丢失。
- 测试中补了“世界图第 i 个 POI 对应第 i 个内部场景”的顺序断言，保证详情卡「进入景点」的映射有测试保护。
- 当前 `test_core`：**1671 pass / 0 fail**；生产核心 `include/algo`, `include/core`, `src/core`, `src/index`, `src/service` 已复查 `std::sort/next_permutation/reverse/lower_bound/find_if` 等调用为 0（`std::swap/hypot` 等基础工具不计）。

## 4. 可以写进报告的真实句子

- “大图的入口连通由自写 Kruskal（并查集 + 二叉堆）生成；它只连入口点，景点内部仍用各自的真实路网。”
- “A* 仅用于静态距离路线，启发式为 0.85×欧氏距离；时间/混合路线保持 Dijkstra；单元测试与 Dijkstra 对拍。”
- “推荐/搜索/日记的 Top-K 用自写小顶堆，不全排序；E2 对拍全排序结果。”
- “Huffman 用自写堆建树；E10 对比无压缩、Huffman、实验版 LZSS；生产只接 Huffman。”
- “E1 的冒泡/插入/快排/归并/堆排是自写对比实现；生产排序用堆/top-K/插入排序，不把实验实现直接说成所有功能主路径。”

## 5. 复现命令

```powershell
# 构建 + 测试（当前分支 1671 pass）
cmake --build build --target travel test_core -j 8
.\build\test_core.exe
# 查看生产源码有没有 std::sort（应为 0）
Select-String -Path src\**\*.cpp,include\**\*.h -Pattern 'std::sort\s*\('
# 复现入口坐标
python tools\build_world_origins.py
```
