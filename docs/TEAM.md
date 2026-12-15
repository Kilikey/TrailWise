# 团队协作说明（v1）

> 目标：三个人并行把「行迹」做到能验收 —— **功能完整优先**，不追求过度解耦；
> 仓库只有一个，最后用 AI 帮忙合并，但合并后必须人工跑测试 + 开界面点一遍。

## 1. 现在的底子

- 已可运行：Qt 6.11 界面 + 真实 OSM 地图（北邮西土城校区 / 颐和园）+ 自研容器 / 堆 / 位图 /
  图 / Dijkstra / top-K / 索引层（名称哈希 + 前缀 Trie + bigram 倒排 + 类别位图）。
- `test_core` 62 项断言（含索引与朴素实现对拍），`cmake` 一键构建，`dist/` 可独立运行。
- 还没做的（按计划书编号）：
  - F1 推荐入口 + 兴趣过滤、F2 热度动态更新、F4 复合排序、F9 周边类别过滤
  - F6 96 时间片时变、F7 多交通状态扩展、F8 多点闭环（TSP）
  - F10–F14 日记全套 + 全文检索 + 压缩 + AIGC
  - F15 用户/登录（≥10 个账号）
  - 210 个场景、11 组对比实验、报告 8 项 + 用户手册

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
- 每天 22:00 前把自己的分支合到 `main`（小步合并，避免最后大冲突）；每周打 tag（`w1`、`w2`…）。
- 冲突处理：`git pull --rebase`，小步改；**禁止 force push main**。

## 4. 分工（按计划书 7.2 的三条线）

| 人 | 负责 | 主要文件 | 关键交付 |
|---|---|---|---|
| 闭君耀（组长） | 路线全家桶：96 时间片时变、多交通状态扩展（步行/自行车/电瓶车+换乘）、多点闭环（枚举 / Held-Karp / 分支限界 / 最近邻+2-opt，带 gap）、多点 UI、集成与验收、进度 | `include/algo/*`、`include/service/*`、`src/ui/MainWindow.*` 路线部分 | F6、F7、F8 可演示；M4/M5 验收 |
| 石 | 数据与索引：210 场景生成器、真实模板抓取、设施补齐、数据 QA 脚本；推荐（兴趣位图、惰性堆+版本号）、F4 复合排序、F9 周边类别过滤；E2/E3/E8 基准 | `tools/*`、`data/*`、`include/index/*`、`src/service/AppService.cpp` | 210 场景 + 数据达标；推荐/查询完成 |
| 王 | 日记与界面：日记编辑器/浏览/评分/推荐、全文检索（bigram 倒排）、Huffman 无损压缩、AIGC 接口+本地兜底、登录/用户存储、整体视觉 | `src/ui/*`、`service/diary`、`index/DiaryIndex` | F10–F15 可用；界面验收 |

**共享责任**：测试用例、README、`docs/decision-log.md`、最终报告（8 项按计划书第 7 页）。

## 5. 210 个场景怎么分（**不是抓 200 张地图**）

课件说“景区和校园内部可以一致”，所以是 **少量真实模板 × 实例化**：

1. **模板**：在现有 2 个（北邮西土城校区、颐和园）基础上，每人再补 1–2 个真实模板（圆明园、天坛、清华、北大、奥森、故宫…）。
   方法：改 `tools/fetch_osm.py` 里的 `SCENES`（bbox / start / view），跑一次。每个模板必须**先达标**：
   - 建筑 ≥ 20（我们按具名建筑 + 轮廓算）
   - 服务设施 ≥ 10 种、≥ 50 个（**注意：颐和园当前 24 个 / 8 种，不达标，要先补**）
   - 有向边 ≥ 200
   不合格的模板在 `tools/check_scenes.py` 里会直接标红。
2. **场景元数据分 3 个文件**（避免 CSV 行冲突）：`tools/scenes_meta_bi.csv`、`tools/scenes_meta_shi.csv`、`tools/scenes_meta_wang.csv`，
   每人 70 行，列：`name,type,template,heat,rating`（名字用真实的北京高校校区/公园名录；type 取 校园/景区）。
3. **石** 写 `tools/build_scenes.py`：合并 3 个文件 → 210 条场景，复制模板的节点/边/POI/面域/轮廓，
   对新场景做热度/评分/拥挤度的扰动（不要 210 个场景完全一样）。
4. 场景总数 ≥ 200、每场景数据达标，由 `tools/check_scenes.py` 统一检查；**只有石提交 `data/`**。

## 6. 接口约定（先冻结，只加不改）

- 对外入口只有 `include/service/AppService.h`：新功能加方法，不改老签名。
- 公共数据结构（`SceneData / Poi / Area / Edge / SceneMeta`）加字段可以，但必须**在组里说一声**，并同步 CSV 列（README 的表）。
- 新功能要求**不打开界面也能调**（写进 `test_core` 或 bench），界面只消费结果。
- `cat` 类别号、`vehMask`、`roadType`、CSV 列的含义见 README，禁止私自改语义。
- 新索引/算法先加头文件（`include/`），再写实现；别人据此写 UI/测试。

## 7. 测试与节奏

- 合并前：`cmake --build build` + `build\test_core.exe` 必须全过；每个新功能至少加 3 条断言（正常/边界/异常）。
- 每天 15 分钟站会（20:00）：昨天做了什么 / 今天做什么 / 卡在哪。
- 里程碑（计划书第 8 章）：
  - **M3 12/20**：推荐入口 + 兴趣 + F4 + F9 类别过滤 + E3 初版
  - **M4 12/27**：F6 时变 + F7 多交通 + E4–E6
  - **M5 01/03**：F8 TSP + 日记/检索/压缩/AIGC + E7/E9/E10
  - **M6 01/10**：集成 + 全部 11 组实验数据 + 缺陷收敛
  - **M7 01/15**：报告定稿 + 提交包（`姓名1-姓名2-姓名3/`）+ 演示彩排

## 8. 让 AI 帮忙整合的正确姿势

1. **小步合并**：每 1–2 天合一次，AI 面对的是小 diff，而不是 3000 行冲突。
2. 给 AI 的输入：冲突的 diff + `include/` 头文件 + 失败测试输出；明确要求“**只解决冲突、不改行为**”。
3. AI 合并后**必须人工**：跑 `test_core`、跑 bench、开界面点一遍主要流程；看 `cat` 码/CSV 列有没有被改。
4. 大冲突优先“保留主分支骨架 + 手工搬新功能”，不要整文件覆盖。
5. 每次 AI 生成的代码都当作 PR 来审：至少一人看过、能解释每一段在干什么。

## 9. 近三天（12/15–12/17）

- 今天：push 仓库 + 拉队友；建 3 个 issue（推荐 / 路线 / 日记），每人认领；石开始 210 场景 + 模板达标；闭开始时变时间片原型；王开始日记数据模型 + 界面草图。
- 12/16–12/17：每天 22:00 合 `main`；先让“推荐入口、周边类别过滤、时变路径”各有一个能跑的最小版本。
- 12/19：集成 + 跑测试 + 做 E3 初版基准，准备 12/20 的 M3。
