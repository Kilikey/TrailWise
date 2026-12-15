# 决策记录

> 记“当时为什么这么做”，避免两个月后谁也说不清。每条：背景 / 选项 / 结论 / 影响。

## D1 技术栈：Qt 6.11.1（mingw_64）+ C++17 + CMake + Ninja

- 背景：机器上只有 `D:\Qtc\6.11.1\mingw_64`，没有 MSVC 套件（虽然装了 VS 2022）。
- 结论：Qt Creator 里选 MinGW 13.1.0 64-bit Kit；命令行用 `D:\Qtc\Tools\...` 下的工具链。
- 影响：`Qt 5.15` 是计划书里的旧写法，实际环境是 Qt 6.11.1（计划书对应 4 处待改）。

## D2 先做「可运行的地图壳 + 真实算法」，不做假 UI

- 背景：模板阶段容易做成只有画面的空壳。
- 结论：界面上的搜索、路线、周边分别走 `AppService`（topK / Dijkstra / 截断 Dijkstra），
  数据从 `data/*.csv` 真实装载；宁少几个功能，也不做假数据。
- 影响：演示时每个数字都能说出算法来源。

## D3 自研容器放在 core，UI 允许用 Qt 容器

- 背景：学习通/老师要求“核心算法基于自己设计的数据结构”。
- 结论：`include/core`、`include/algo` 不出现 `std::vector`/`std::map`；`ui/` 可以用 `QVector`、`QString`。
- 影响：`core::Vector`、`Heap`、`StrMap` 先行，后续 Trie / 位图 / 倒排直接复用。

## D4 数据用 CSV，不用 SQLite

- 背景：计划书 3.1 已定“自定义格式 + 自研索引”，数据库会把索引变成黑盒。
- 结论：CSV 便于人眼核对、Git diff、脚本生成；后续再打包成 `.tmap` 二进制。
- 影响：`DataStore` 只读 CSV；CSV 字段顺序是接口契约（见 README 表格）。

## D5 界面结构：全屏画布 + 四角悬浮卡片

- 背景：参考高德 / 腾讯地图，要求“简洁、高大上”。
- 结论：地图铺满，左上品牌+搜索+类别，左下详情卡，底部路线卡，右侧图层/定位/缩放。
  颜色只用一个主色 `#1677FF`，其余走中性灰；卡片 16px 圆角 + 1px 描边 + 柔和投影。
- 影响：所有悬浮控件在 `MainWindow::relayout()` 里统一摆位，窗口缩放时自动避让。

## D6 中文路径：建 ASCII junction

- 背景：`moc` 在 Qt 6.11.1 + MinGW 下无法把输出写到含中文的路径（`Cannot create ... No such file or directory`）。
- 选项：改英文目录名 / 每次手动复制到英文目录 / 建 junction。
- 结论：`New-Item -ItemType Junction -Path D:\dev\travel -Target <真实目录>`，一律用 `D:\dev\travel` 访问。
- 影响：Qt Creator 和命令行都用 junction 路径；换机器重建一次。

## D7 场景 `startNode` 必须换算成局部下标

- 背景：CSV 里节点 id 是全局的，`startNode` 也写成全局 id；初版直接当成本场景下标用。
- 现象：校园场景“看起来正常”（id 1 恰好落在图上），景区场景一路“暂不可达”。
- 结论：装载 nodes 之后立即做 `startNode = globalToLocal[startNode]`。
- 影响：`test_core` 增加了两个场景的“全部 POI 可达”断言，防止再犯。

## D8 设施点在默认视野隐藏

- 背景：60 个设施点一上来全画，地图像撒了彩纸，和高德“缩小时只留主干”不一致。
- 结论：默认只画楼宇与名称；缩放到 1.35× 以上、或选中某个类别、或悬停/选中时才出现设施点。
- 影响：默认视野干净；类别 chip 一点，对应设施立刻出现。

## D9 数据换成 OSM 真实地图（v0.2）

- 背景：合成的方格路网“一眼假”，课程要求也明确“尽量接近真实景区和校园，建议爬取真实地图数据”。
- 做法：`tools/fetch_osm.py` 用 Overpass API 抓取两个场景（北邮西土城校区 way 279303636、颐和园 way 29228773），
  包含 highway 路网、building 建筑（含 multipolygon relation）、amenity/shop/tourism/leisure/natural/landuse 面域与点。
- 输出：新增 `footprints.csv`（真实建筑轮廓），`areas.csv` 增加 5 校园/园区、6 步行广场；`scenes.csv` 增加初始视野列。
- 版权：© OpenStreetMap contributors，ODbL 1.0；界面右下角与 README 均有署名。
- 影响：校园 1115 节点 / 2394 边 / 143 POI；颐和园 2885 节点 / 5898 边 / 80 POI；都比课程的 200 边下限高一个量级。

## D10 真实数据的四个坑（都已修，后来人别再踩）

1. **`out geom tags` 不返回 way 的 `nodes`**：路网全部被跳过（0 条边）。必须用 `out geom`。
2. **简化会把交叉口删掉**：DP 简化不保留“被多条路共享的节点”，拓扑被切断（145 个 POI 只有 4 个可达）。
   现在不做简化；若以后要做，必须按“共享节点 + 端点”分段简化。
3. **起点的最近节点可能落在孤立分量**：园外绿道和园内步道在 OSM 里并不连通，按坐标取最近节点会让路线绕湖 2.9 km。
   现在按“包含 POI 最多的连通分量”为主分量，起点和所有 POI 吸附进去。
4. **节点/POI id 必须全局唯一**：初版每个场景从 1 开始编号，两个场景 id 冲突，导致场景 2 的图错乱。

## D11 初始视野改成每场景显式给定

- 背景：按全部节点/POI 求包围盒时，校园场景会把周围的北师大、电影学院都框进去，初始画面太空。
- 结论：`scenes.csv` 加 `viewMinX/Y/MaxX/Y`（校园用北邮 way 的 bbox，颐和园用公园 way 的 bbox），`resetView` 优先用它。
- 影响：打开就占满屏幕；出路线时再调用 `focusRoute` 把整条路线框进“避开底部路线卡”的区域。

## D12 build/data 的复制坑

- 背景：`Copy-Item -Recurse data build\data` 在 `build\data` 已存在时会复制成 `build\data\data`，
  导致程序仍读旧数据（现象：改了数据但界面不变）。
- 结论：手工复制前先删目标目录；CMake 的 `file(COPY ...)` / `copy_directory` 会覆盖，靠重新 build 也可以。


## D13 查询走索引（v0.3）

- 背景：课程明确“查询不能使用 O(n) 复杂度”，而 v0.2 的 `AppService::search` 是全表扫描。
- 结论：新增 `core/Bitmap.h` 与 `index/SceneIndex.h/.cpp`，一个场景建一套索引：
  - 名称哈希（完全相等，`StrMap`）
  - UTF-8 字节前缀树（前缀，节点内 `Vector<Child>`，扇出小）
  - 名称字节 bigram + unigram 倒排（子串），多个 bigram 的倒排表**按长度升序做有序归并求交**，再回查确认；
  - 类别位图（编号 1–22），多关键字（空格分隔）按 AND 用位图求交；
  - 候选集上再做“评分/热度 + 名称命中加权”的 top-K（`ds::topK`）。
- 语义：多关键字的每一项都要命中（名称包含，或该 POI 所属类别名包含），与原 `search` 单词查询行为一致。
- 测试：拿“改索引前的朴素实现”当参考，用真实名字的前缀/中段/整名、类别名、多关键字、空格组合、
  空查询等共 594 + 882 组（查询 × 类别）对拍，候选集合 0 差异；另有 `Bitmap` 单测与 top-K 语义断言。
  测试过程中先发现的是“对拍参考写错了”（把‘类别名包含’写成‘任意类别都命中’），修正后索引通过。
- 性能（临时基准，`-O2`，非正式 E3）：
  - 100k POI、2000 次选择性查询（如“地点1234”）：索引 0.25 ms/次，线性扫描 0.75 ms/次（约 3×）。
  - 80 POI（颐和园）：索引 1.3 µs/次，线性 2.1 µs/次（1.5×）——小数据量下差距不明显，重点是渐近性。
  - 优化点：bigram 求交最初是“每个 bigram 新建一张 12.5 KB 位图再与”，10 万条下只有 2×；
    改成倒排表有序归并后升到 3×（省掉每查询约 10 次 12.5 KB 分配/清零）。位图仍用于类别过滤与最终候选集。
- 影响：后续 F1（推荐）、F4（多关键字排序）都复用 `SceneIndex`；`AppService::search` 只委托，不再含扫描代码。

## D14 执行计划书 v2 与 200 场景模板（12/15）

- 背景：v1 计划书的排期与分工过于笼统；讨论后确定“先三人一起把 210 个场景搭起来，再按三条功能线并行”。
- 交付：
  - `docs/计划书v2-200场景与三人分工.docx`（23 页，含 PPT 要求对照、现状、7 模板方案、200 场景冲刺分工与步骤、F1–F15/E1–E11 负责人与日期、接口/数据契约、协作流程、风险、任务模板）；同名 PDF 预览。
  - `tools/scene_names_start.csv`：210 个起步场景名（105 景区 + 105 校园），owner = 闭/石/王 各 70。
  - `tools/make_meta_files.py` 已生成 `tools/scenes_meta_{bi,shi,wang}.csv`（各 70 行，`template/heat/rating` 待填）。
  - `tools/scenes_meta_template.csv`（示例）、`.github/pull_request_template.md`、`.github/ISSUE_TEMPLATE/{task,bug_report}.md`、
    `docs/weekly/TEMPLATE.md`、`docs/experiments/{TEMPLATE.md,_template.csv}`、`docs/llm-log/TEMPLATE.md`、`docs/report/TEMPLATE.md`。
  - 计划书由 `docs/_plan_build/build_plan_v2.py` 生成，改计划后重跑该脚本即可。
- 数据现状（check_scenes.py）：场景 2/200；北邮西土城校区 PASS；颐和园 设施 32/50（10 种 PASS）；用户 0。
- 排期：12/16–12/17 场景冲刺（tag `w3`）；12/18 起 闭=路线、石=数据+推荐/查询（含日记索引）、王=日记/用户/界面；M3 12/20、M4 12/27、M5 01/03、M6 01/10、M7 01/15。
