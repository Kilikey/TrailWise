# 团队协作说明（v2）

> 目标：三个人并行把「行迹」做到能验收 —— **功能完整优先**，不追求过度解耦；
> 仓库只有一个，最后用 AI 帮忙合并，但合并后必须人工跑测试 + 开界面点一遍。
>
> 完整执行计划（23 页，含 200 场景冲刺与每人周任务）见
> `docs/计划书v2-200场景与三人分工.docx`（预览 PDF 同名）。本文件是它的速查版。
>
> 当前进度（2026-12-16）：7 套真实模板（210 场景）与 12 个用户账号已就绪，`check_scenes.py` 总体 PASS；
> 推荐入口/兴趣位图/动态热度（F1/F2）、搜索排序（F4）、周边类别过滤（F9）、时变与多交通（F6/F7）、
> 多点闭环（F8）、登录/注册（F15）已完成；对比实验 **E1–E11 已全部入库**（`docs/experiments/`）。
> 日记 F10–F14、AIGC 旅游动画、本人/admin 日记权限已完成，`test_core` 1456 项通过。
> 验收走查、PPT 要求对照、提交包脚本与中文路径修复已入库（`docs/acceptance/`、`tools/package_submission.ps1`）。
> 报告 8 章草稿、用户手册、小论文、周报、可用性测试模板已产出；E9–E11/文档撞车已合并（详见 decision-log D26）。
> 下一步：报告套学校模板成 `report.doc` + 5 人可用性测试 + 最终提交包；AIGC 真实外部模型/多模型对比（有 API key 时）。
> 另：**210 张独立真实地图**已分配（闭 001–070、石 071–140、王 141–210）；工作表 `work/README.md`，存图/防冲突规则 `maps/README.md`；当前 `data/` 仍为 7 模板版本，merge 前不影响构建。
> 地图进度（12/28）：**210/210 独立地图已并入 data/**；新增**离线北京大地图/跨场景导航**（205 个场景入路线图 + 5 个远郊展示点；`WorldMapDialog` + `tools/build_world.py`/`check_world.py`）；`check_scenes` PASS、`test_core` 1647 PASS；详见 D40。
>
> 三方 AI 协作细则见 `docs/三方AI约束守则.md`（**v1.1**，2026-12-16；微信速记版：`docs/三方AI约束守则-微信版.md`）。**先认领、分支+PR、共享文件唯一写者、2 小时内推送。**

## 1. 现在的底子

- 已可运行：Qt 6.11 界面 + 7 套真实 OSM 模板（210 场景）+ 自研容器 / 堆 / 位图 /
  图 / Dijkstra / top-K / 索引层（名称哈希 + 前缀 Trie + bigram 倒排 + 类别/兴趣位图）+ 推荐/排序/周边/时变与混合路线/多点闭环。
- `test_core` 1456 项断言（含索引与朴素实现对拍、推荐/动态热度/周边过滤、SHA-256/登录注册、时变/多交通换乘、TSP 四算法对拍、Huffman、日记索引/服务/权限），`cmake` 一键构建；提交包可用 `tools/package_submission.ps1` 生成。
- `data/users.csv` 已有 12 个账号（salt + 口令散列 + 兴趣掩码）；登录 / 注册 / 退出、失败锁定、注册写盘已接入（F15）。
- `data/congestion.csv` 已有 210 场景 × 3 道路类型 × 96 时间片（F6）；`tools/build_congestion.py` 可复现生成。
- 颐和园模板起点已从单向门道修正到主 SCC 节点（约 18 m），21 个实例同步；`fetch_osm.py` 已加入起点 SCC 检查（F8 闭环需要）。
- 对比实验 E1–E11 已入库：`tests/bench/bench_core.cpp`（CMake 目标 `bench_core`）+ `tools/run_experiments.ps1` + `docs/experiments/E1..E11.md/csv`。
- 日记线 F10–F14 已接入：`data/diaries.csv`（24 条）+ `data/media/`（4 张示例图）+ `DiaryIndex` + Huffman + `DiaryDialog`/编辑/评分/推荐/AIGC；AIGC 外部接口可配置，默认走本地 Qt 兜底，记录在 `docs/llm-log/AIGC.md`。
- 报告/文档：`docs/report/report-draft.md`（8 章，E1–E11 已汇总）、`docs/用户手册.md`、`docs/小论文.md`、`docs/weekly/2026-12-16.md`、`docs/可用性测试.md`（待执行）。
- 自研排序：F12/F14 日记排序/推荐已改用自研二叉堆 / `ds::topK`，`DiaryIndex` 去重也用自研堆排序（`docs/decision-log.md` D27）。
- 还没做的：
  - **210 张独立真实地图重做**：每人 70 个；分配表 `work/README.md`，存图/防冲突规则 `maps/README.md`（数据尚未抓取/合并）
  - 报告套学校模板成 `report.doc`（含真实姓名/页码/目录）；小论文/用户手册定稿；5 人可用性测试；最终提交包（`姓名1-姓名2-姓名3/`）
  - AIGC 外部真实模型调用与多模型能力对比（当前接口+mock 验证、本地兜底；记录见 `docs/llm-log/`）
  - E9 1 万篇常见词倒排 0.7×（选择性查询才占优；有序归并优化留在本地备份分支，需同机重跑后再合入）
  - 登录/注册、拖拽缩放、视频播放等人工交互尚未在最终代码上点验

## 2. 仓库与第一次推送

本地已经 `git init` 并做了首次提交（分支 `main`）。把仓库推到 GitHub 私有库：

```powershell
cd "D:\Backup\Documents\File\Homework\数据结构\数据结构大作业-工程"
git remote add origin https://github.com/<你的账号>/travel-plan.git
git push -u origin main
```

GitHub 上 Settings → Collaborators 加另外两位。两人**克隆到 ASCII 路径**（重要，见下）：

```powershell
git clone https://github.com/<你的账号>/travel-plan.git D:\dev\travel
```

> 为什么必须 ASCII 路径：这台机器上 `moc` 无法把输出写到含中文的路径（`Cannot create ... No such file or directory`）。
> 克隆到 `D:\dev\travel` 就直接是纯英文路径，不用再建 junction。
> 如果已经在中文目录里，也可以建 junction：`New-Item -ItemType Junction -Path D:\dev\travel -Target <真实目录>`。

**不要提交**：`build/`、`dist/`、`tools/_cache/`、`__pycache__/`（`.gitignore` 已配）。
`data/` 是小文件（约 500 KB）要提交；**只有石负责改/生成 `data/`**，其余人 `git pull` 取最新数据。

## 3. 分支与提交

- `main`：永远能编译、`test_core` 全绿、界面能起。
- 功能分支：`feat/<谁>-<功能>`，例如 `feat/wang-diary`、`feat/shi-recommend`、`feat/bi-tsp`。
- 合并：走 Pull Request，**至少 1 人看**；PR 描述写清“改了什么、怎么测的”。
- 提交信息：`feat|fix|refactor|test|docs|bench(scope): 描述`，一次提交只做一件事。
- 每个工作段（最长约 2 小时）结束前把分支 push 并开 PR，由集成人合并到 `main`（小步合并，避免最后大冲突）；每周打 tag（`w1`、`w2`…）。
- **禁止直接 push `main`**；`main` 只由集成人（闭）在 PR 审查后更新。实验/报告/共享文件遵守“一稿一主”（见三方 AI 守则 v1.1 0.0 节）。
- **合并/更新后必须 push 到 GitHub**：功能分支随时 push，集成人合并后 `git push origin main`；
  本机若推不上去，用 `powershell -NoProfile -ExecutionPolicy Bypass -File tools\push_github.ps1`。
- **每次开始写需求/做更新前，先同步并查看协作方提交**（2026-12-15 约定）：`git fetch origin`；若 `origin/main`
  有新的提交，先 `git pull --ff-only` 更新，并报告“谁推的、提交信息、改了哪些文件/模块、有什么影响”；
  后续需求、文档和实现都按最新版本写。
- **相互约束**（2026-12-15 约定）：协作方若直接改底层（`core/algo/index/store/service`）、大面积重构、
  改数据契约（CSV 列、`cat`/`vehMask` 语义）、改公共接口签名、删除文件或改写 Git 历史/force push，
  要先暂停、在群里说明并由用户确认后再整合；我们做同类改动也同样先说明。
- 冲突处理：`git pull --rebase`，小步改；**禁止 force push main**。

## 4. 分工（按计划书 7.2 的三条线）

| 人 | 负责 | 主要文件 | 关键交付 |
|---|---|---|---|
| 闭君耀（组长） | 路线全家桶：96 时间片时变、多交通状态扩展（步行/自行车/电瓶车+换乘）、多点闭环（枚举 / Held-Karp / 分支限界 / 最近邻+2-opt，带 gap）、多点 UI、集成与验收、进度 | `include/algo/*`、`include/service/*`、`src/ui/MainWindow.*` 路线部分 | F6、F7、F8 可演示；M4/M5 验收 |
| 石 | 数据与索引：210 场景生成器、真实模板抓取、设施补齐、数据 QA 脚本；推荐（兴趣位图、惰性堆+版本号）、F4 复合排序、F9 周边类别过滤；**日记的哈希精确查找与 bigram 倒排（F10/F11 索引侧）**；E1/E2/E3/E8 基准 | `tools/*`、`data/*`、`include/index/*`、`src/service/AppService.cpp` | 210 场景 + 数据达标；推荐/查询/索引完成 |
| 王 | 日记与界面：日记编辑器/浏览/评分/推荐、Huffman 无损压缩、AIGC 接口+本地兜底、登录/用户存储、210 场景切换菜单、整体视觉；E9/E10/E11 | `src/ui/*`、`service/diary`、`index/DiaryIndex` | F10–F15 可用；界面验收 |

**提交身份（2026-12-17 用户确认）**：**王 = `15642388582@163.com`**。目前共用 `Kilikey` GitHub 账号，Git 作者显示为 `Kilikey`；石、闭的提交邮箱待补。以后各自使用本人账号/邮箱提交（守则 v1.1 第 0.0 节第 7 条）。

**共享责任**：测试用例、README、`docs/decision-log.md`、最终报告（8 项按计划书第 7 页）。

## 5. 210 个场景怎么分（**不是抓 200 张地图**）

课件说“景区和校园内部可以一致”，所以是 **7 套真实模板 × 实例化**（详见计划书第 3–4 章）：

| 模板 | 类型 | 负责人 |
|---|---|---|
| 北邮西土城校区 | 校园 | 已有（已达标） |
| 颐和园 | 景区 | 已有；石补到设施 ≥50（当前 32 个、10 种） |
| 圆明园 / 天坛公园 | 景区 | 闭 |
| 清华大学 | 校园 | 石 |
| 奥林匹克森林公园 / 北海公园 | 景区 | 王 |

1. **抓模板**：改 `tools/fetch_osm.py` 的 `SCENES`（bbox / start / view），跑一次；每个模板先达标（建筑 ≥20、设施 ≥50 且 ≥10 种、边 ≥200）。
2. **场景名单**：`tools/scene_names_start.csv`（210 条：105 景区 + 105 校园，owner = 闭/石/王 各 70）；`tools/make_meta_files.py` 已拆出 `tools/scenes_meta_{bi,shi,wang}.csv`，每人填 `template / heat / rating` 三列。
3. **石** 写 `tools/build_scenes.py`：`data_templates/` + 3 个 meta → `data/`（210 场景，id 全局唯一，热度/评分/拥挤度按场景扰动）；重新分配 `startNode/nodeId`。
4. **石** 扩展 `tools/check_scenes.py`（支持模板目录）；场景总数 ≥200、每场景达标；**只有石提交 `data/`**。
5. 场景菜单列出 210 项并支持搜索；随机抽 6 个场景（3 校园 + 3 景区）做搜索/路线/周边点验。

## 6. 接口约定（先冻结，只加不改）

- 对外入口只有 `include/service/AppService.h`：新功能加方法，不改老签名。
- 公共数据结构（`SceneData / Poi / Area / Edge / SceneMeta`）加字段可以，但必须**在组里说一声**，并同步 CSV 列（README 的表）。
- 新功能要求**不打开界面也能调**（写进 `test_core` 或 bench），界面只消费结果。
- `cat` 类别号、`vehMask`、`roadType`、CSV 列的含义见 README，禁止私自改语义。
- 新索引/算法先加头文件（`include/`），再写实现；别人据此写 UI/测试。

## 7. 测试与节奏

- 合并前：`cmake --build build` + `build\test_core.exe` 必须全过；每个新功能至少加 3 条断言（正常/边界/异常）。
- 每天 15 分钟站会（20:00）：昨天做了什么 / 今天做什么 / 卡在哪。
- 里程碑（见计划书第 5.6 节）：
  - **M3 12/20**：210 场景（12/17）+ F1/F2/F4/F9 + E2/E3 初版
  - **M4 12/27**：F6 时变 + F7 多交通 + F15 用户 + F10/F12 + E4–E6
  - **M5 01/03**：F8 TSP + F11/F13/F14 + AIGC + E7/E9/E10
  - **M6 01/10**：集成 + 全部 11 组实验数据 + 缺陷 ≤5 + 报告初稿
  - **M7 01/15**：报告定稿 + 提交包（`姓名1-姓名2-姓名3/`）+ 演示彩排
  - **M8 01/16–01/24**：缓冲

## 8. 让 AI 帮忙整合的正确姿势

1. **小步合并**：每 1–2 天合一次，AI 面对的是小 diff，而不是 3000 行冲突。
2. 给 AI 的输入：冲突的 diff + `include/` 头文件 + 失败测试输出；明确要求“**只解决冲突、不改行为**”。
3. AI 合并后**必须人工**：跑 `test_core`、跑 bench、开界面点一遍主要流程；看 `cat` 码/CSV 列有没有被改。
4. 大冲突优先“保留主分支骨架 + 手工搬新功能”，不要整文件覆盖。
5. 每次 AI 生成的代码都当作 PR 来审：至少一人看过、能解释每一段在干什么。

## 9. 近三天（12/15–12/17：200 场景冲刺）

- **12/15 晚**：push 仓库 + 拉队友；建 3 个 issue（场景冲刺 / 推荐与查询 / 路线）并认领；每人开 `feat/<谁>-scenes`；石开始改 `fetch_osm.py` 输出到 `data_templates/` 并写 `build_scenes.py` 骨架。
- **12/16**：每人抓自己的模板（闭：圆明园/天坛；石：清华 + 颐和园补设施；王：奥森/北海）；填各自的 70 行 `scenes_meta_*.csv`；石合并模板。
- **12/17**：石生成 210 场景 + `check_scenes.py` 总体 PASS；王接 210 场景搜索菜单；晚上合 `main`，打 tag `w3`。
- **12/18 起**：进入三条功能线（推荐/查询、路线、日记/用户/界面），具体见计划书第 5 章。12/20 M3。
