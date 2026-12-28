# TrailWise · 行迹（个性化旅游系统，Qt 6 / C++17）

《数据结构》大作业的工程骨架。目标是把**计划书里的分层与数据格式先落地**，让三个人从第一周就能并行：
界面长成高德 / 腾讯地图那种「浅色底图 + 白卡片 + 蓝色主色」的克制样子，底层是自己写的容器、图和最短路，
没有一行 Qt 代码混进算法层。

> 当前状态：可运行（2026-12-22 独立地图版）。场景数据为 **OpenStreetMap 真实数据**：**210 张互不相同的独立地图**（闭/王/石各 70；校园 105 / 景区 105；`maps/` → `tools/merge_maps.py` → `data/`），场景菜单可搜索；推荐支持兴趣 Top-10（F1）与点赞后动态刷新（F2），
> 搜索支持综合/热度/评分排序（F4），周边支持类别过滤（F9）；路线支持时变拥挤度（96 时间片）与可混合换乘（F6/F7）；
> 多点闭环支持全排列 / Held-Karp / 分支限界 / 最近邻+2-opt 与 gap（F8）；多用户登录/注册与按用户兴趣推荐已接入（F15）。
> 11 组对比实验 E1–E11 已全部入库（`docs/experiments/`）；`tools/run_experiments.ps1` 可一键复现。
> **大地图（2026-12-28 更新）**：普通启动默认打开 **离线「跨场景导航」大地图**（离线高德静态底图 + 513 段预取道路 + 210 个场景点/205 场景入网 + 选起终点路由）；顶部按钮也可再次打开；关闭后回到真实场景。旧「大地图 · 全国景点连通」入口层（Kruskal MST 直线）保留在服务/测试中，但不再出现在场景菜单、也不再默认显示。
> **入口层与边界**：入口在 `data/world_origins.csv`；离线大地图数据 `data/world_*.csv` + `world_bg.png`；见 [docs/big-map.md](docs/big-map.md)。
> **课程算法对照**：A*（静态距离）与 Kruskal（大地图入口连通）已补真实自写实现；逐项对照/缺口/报告口径见 [docs/course-algorithm-audit.md](docs/course-algorithm-audit.md)。
> 报告已生成 `docs/report/report.doc`（封面 + 目录 + 8 章 + 7 张截图，22 页；另附可编辑 `.docx` 与预览 `.pdf`），用户手册、小论文草稿、周报与可用性测试模板已产出（`docs/report/`、`docs/用户手册.md`、`docs/小论文.md`）。
> 验收走查、PPT 要求对照与提交包准备见 [`docs/acceptance/`](docs/acceptance/README.md)；教学提交包用 `tools/package_submission.ps1`。
> 旅游日记 F10–F14（标题精确查找 / 全文检索 / 目的地·热度·评分排序 / Huffman 压缩 / 日记推荐）与 AIGC 旅游动画（外部接口 + 本地 Qt 兜底）已接入。
> 提高项 **行迹小助手**已接入：一句话（场景 + 方式 + 时间 + 地点）→ 最近的 POI 单点路线或多点 TSP 闭环；**可选 DeepSeek 在线 AI 解析/解释，无 key 或断网自动回退本地离线规则解析**。
> 真实路网、真实建筑轮廓、真实湖面绿地、真实 POI 名称。
> 数据版权：© OpenStreetMap contributors，ODbL 1.0，界面上有署名。
>
> **团队协作**（仓库地址、分支约定、三人分工、210 个场景怎么拆）见 [docs/TEAM.md](docs/TEAM.md)；
> **完整执行计划（200 场景冲刺 + 每个人到验收前的周任务 + 任务模板）**见
> `docs/计划书v2-200场景与三人分工.docx`（预览 PDF 同名）；
> 数据是否达标用 `python tools/check_scenes.py` 检查；
> 模板文件：`tools/scenes_meta_template.csv`、`tools/scene_names_start.csv`、`.github/pull_request_template.md`、
> `docs/weekly/TEMPLATE.md`、`docs/experiments/TEMPLATE.md`、`docs/llm-log/TEMPLATE.md`、`docs/report/TEMPLATE.md`。
>
> **协作约定（2026-12-16 v1.1）**：所有改动推功能分支（`feat/<owner>-<主题>`）并开 PR，由集成人合并到 `main`；
> 不直接推 `main`；每个工作段（最长约 2 小时）至少 push 一次。合并后推 `main` 到 https://github.com/Kilikey/TrailWise ；
> 本机若因 DNS/代理问题推不上去，运行 `powershell -NoProfile -ExecutionPolicy Bypass -File tools\push_github.ps1`。
>
> 每次动手前先 `git fetch origin` 看协作方有没有新提交、先认领任务/实验/文件；有更新就同步并报告影响。
> 协作者若改底层、大面积重构、改数据契约/接口签名，先暂停并向用户报告确认（详见 `docs/TEAM.md` 第 3 节）。
> 三方 AI 协作细则见 [docs/三方AI约束守则.md](docs/三方AI约束守则.md)（**v1.1**，2026-12-16；微信速记版：[docs/三方AI约束守则-微信版.md](docs/三方AI约束守则-微信版.md)）。

## 先看效果

| 校园（选中 + 路线） | 景区（颐和园） |
| --- | --- |
| ![校园](docs/shot_scene1.png) | ![景区](docs/shot_scene2.png) |
| ![搜索](docs/shot_search.png) | ![图层](docs/shot_layers.png) |
| ![场景菜单](docs/shot_scene_menu.png) | ![场景搜索](docs/shot_scene_menu_search.png) |
| ![推荐](docs/shot_recommend.png) | ![周边类别](docs/shot_nearby.png) |
| ![登录](docs/shot_login.png) | ![注册](docs/shot_register.png) |
| ![时变路线](docs/shot_route_f6.png) | ![混合交通](docs/shot_route_mixed.png) |
| ![多点闭环](docs/shot_tour.png) | ![混合多点闭环](docs/shot_tour_mixed.png) |
| ![旅游日记](docs/shot_diary.png) | ![写日记](docs/shot_diary_editor.png) |
| ![日记推荐](docs/shot_diary_recommend.png) | ![AIGC 旅游动画](docs/shot_aigc.png) |
| ![日记全文检索](docs/shot_diary_search.png) | ![AIGC 外部接口验证](docs/shot_aigc_remote.png) |
| ![一句话小助手](docs/shot_assistant.png) | ![小助手规划路线](docs/shot_assistant_route.png) |
| ![小助手多点闭环](docs/shot_assistant_tour.png) | |

## 构建

环境：Qt 6.11.1（mingw_64）+ MinGW-w64 GCC 13.1 + CMake 3.30 + Ninja，装在 `D:\Qt`。

**一、Qt Creator（推荐）**
1. 打开 `D:\dev\travel\CMakeLists.txt`（见下面「中文路径的坑」，请打开 junction 路径，不要直接打开中文目录）。
2. Kit 选 **MinGW 13.1.0 64-bit**（这台机器上 Qt 只有 mingw_64 套件，没有 MSVC 套件）。
3. 配置后直接 Run，可执行文件在 `build/travel.exe`。

**二、命令行**

```powershell
$env:PATH = "D:\Qt\Tools\mingw1310_64\bin;D:\Qt\Tools\Ninja;D:\Qt\Tools\CMake_64\bin;D:\Qt\6.11.1\mingw_64\bin;" + $env:PATH
cmake -S D:/dev/travel -B D:/dev/travel/build -G Ninja -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH=D:/Qt/6.11.1/mingw_64 `
      -DCMAKE_CXX_COMPILER=D:/Qt/Tools/mingw1310_64/bin/g++.exe
cmake --build D:/dev/travel/build -j 8
.\build\test_core.exe        # 核心层 1671 项断言（含索引对拍、210 场景、路线、TSP、Huffman、日记索引/服务）
.\build\travel.exe           # 启动界面（需要 Qt 的 bin 在 PATH 里）
.\build\bench_core.exe data docs\experiments   # E1–E11 对比实验（或 tools\run_experiments.ps1）
```

**中文路径的坑（必读）**

`moc` 在这台机器上**无法把输出写到含中文的路径**（会报 `Cannot create ... Error: No such file or directory`）。
源码目录 `数据结构\数据结构大作业-工程` 带中文，所以建了一个 ASCII junction：

```powershell
New-Item -ItemType Junction -Path D:\dev\travel -Target "D:\Backup\Documents\File\Homework\数据结构\数据结构大作业-工程"
```

之后一律用 `D:\dev\travel` 访问，源码实际位置不变。换机器时重建一次这个 junction 即可。

**三、直接运行（不装开发环境）**

`dist/` 是用 `windeployqt` 打包好的 35 MB 分发目录，双击 `dist/travel.exe` 即可，
不需要 Qt 在 PATH 里（已在干净 PATH 下验证过）。重新打包：

```powershell
windeployqt --release --no-translations --no-opengl-sw --dir dist dist\travel.exe
```

**四、打包分发（应用 + 交接文档 + 源代码）**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\package_release.ps1
```

产物在上一级目录（默认 `D:\Backup\Documents\File\Homework\数据结构\`）：`行迹-个性化旅游系统-v0.3-<日期>.zip`（约 21 MB）。
压缩包内容：`应用\`（= `dist\`，含 Qt 运行库与 data）、`交接文档\`（README、TEAM、计划书 v2、决策记录、截图、各类模板）、
`源代码\`（CMake 工程，不含 build/dist/docs）和根目录的 `00-先读我.txt`。
输出目录可用 `-OutDir` 覆盖；脚本会先清理同名临时目录与旧 zip。

> 注意 `--no-compiler-runtime` 别加，否则会缺 `libgcc_s_seh-1.dll` 等运行库，双击闪退。

**五、教学提交包（老师要求的 `姓名1-姓名2-姓名3/`）**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\package_submission.ps1 `
    -TeamFolder "姓名1-姓名2-姓名3" -ReportPath "D:\path\report.doc" -Zip -SmokeTest
```

生成 `report.doc`、`run.exe`（含 Qt 运行库与 data）、`source_code/`、`document/`；没有正式报告时可加 `-AllowMissingReport` 仅做测试（会写占位文件）。
测试/结果/提交前检查见 [docs/acceptance/最终打包说明.md](docs/acceptance/最终打包说明.md)。

## 目录结构

```
travel/
├── CMakeLists.txt              四个目标：ds_core（静态库）、travel（界面）、test_core（测试）、bench_core（实验）
├── include/
│   ├── core/                   自研容器与图：Vector / Heap / HashMap / Graph / Bitmap / Sha256 / Congestion / Huffman
│   ├── algo/                   TopK（小顶堆）/ Dijkstra（含截断）/ TimeRoute（F6/F7）/ Tsp（F8）
│   ├── index/                  SceneIndex（POI）+ DiaryIndex（标题哈希 / 全文 bigram 倒排）
│   ├── store/                  DataStore：CSV -> 场景数据 + 用户表
│   ├── service/                AppService：搜索 / 路线 / 多点闭环 / 周边 / 推荐 / 登录注册 / 日记 F10–F14；Diary 模型；AiAssistant 一句话解析
│   └── ui/                     Theme / Icons / Widgets / MapCanvas / LoginDialog / MainWindow / DiaryDialog / AigcDialog / AssistantDialog
├── src/                        与 include 一一对应的实现
├── data/                       210 个场景 + world_origins.csv（大地图入口 210 行）+ users/congestion/diaries/media
├── data_templates/             真实模板（7 套）
├── data/users.csv              12 个账号（salt + 口令散列 + 兴趣掩码；见 docs/测试账号.md）
├── data/diaries.csv            24 条种子日记（标题/正文/媒体/热度/评分/标签/Huffman 存档）
├── data/media/                 日记与 AIGC 示例图片（4 张；用户导入的图片/视频也放这里）
├── maps/                       210 张独立真实地图工作区（maps/<bi|shi|wang>/<id>/；规则见 maps/README.md）
├── work/                       210 独立地图工作分配表（每人 70 个；见 work/README.md）
├── tools/fetch_osm.py          从 OpenStreetMap 抓真实模板 → data_templates/
├── tools/build_scenes.py       模板 + scenes_meta_*.csv → data/（210 场景）
├── tools/build_congestion.py   生成 F6 时变拥挤度 data/congestion.csv（96 片 × 3 道路类型）
├── tools/assign_templates.py   把 210 个场景均衡分到 7 套模板
├── tools/make_users.py         生成 data/users.csv（12 个账号）
├── tools/make_diaries.py       生成 data/diaries.csv（24 条）与 data/media/（示例图片）
├── tools/check_scenes.py       数据体检（--templates 可只查模板）
├── tools/scene_names_start.csv 210 个场景名单（每人 70，owner 列）
├── tools/scenes_meta_*.csv     每个场景的 template/heat/rating
├── tools/gen_demo_scene.py     合成的演示数据（备用，输出到 data_demo/）
├── tests/test_core.cpp         核心层断言（当前 1671 项，含索引对拍、TSP 四算法、Huffman、日记索引/服务）
├── tests/bench/bench_core.cpp  E1–E11 对比实验（排序/top-K/查找/路线/范围查询/日记检索/压缩/并发）
├── tools/run_experiments.ps1   一键编译并复现 E1–E11，写 docs/experiments/E*.csv
├── tools/package_submission.ps1 教学目标提交包：姓名1-姓名2-姓名3/{report.doc,run.exe,source_code,document}
└── docs/                       截图、决策记录、测试账号、experiments/E1–E11、llm-log/AIGC、acceptance/验收材料
├── report/                 报告最终文档 report.doc/.docx/.pdf + report-draft.md + 生成脚本说明
    ├── 用户手册.md             用户手册（document/报告第 8 章）
    ├── 小论文.md               ≥2 页 A4 小论文草稿
    ├── weekly/                 周报（2026-12-16.md）
├── 可用性测试.md           5 人真人可用性测试任务卡与记录表（待执行）
├── 可用性测试-AI启发式.md  5 个 AI 画像的启发式走查（高 7/中 9/低 3；非真人）
    └── 三方AI约束守则*.md      三方 AI 协作守则 v1.1 + 微信速记版
```

分层依赖（**只允许向下**，core/algo/index 里不出现 Qt）：

```
ui  →  service  →  algo  →  core
                   ↕
                 store（只被 service 调用）
```

`index/` 已上场（名称哈希 + 前缀 Trie + bigram 倒排 + 类别位图 + 8 个兴趣位图）；下一步的日记索引也复用这一层。

## 已经实现的

**底层**
- `ds::Vector<T>`：连续内存、1.5 倍扩容、拷贝/移动语义（core 层不用 std::vector）
- `ds::Heap<T,Cmp>`：二叉堆，支撑 top-K 与 Dijkstra（懒惰删除）
- `ds::StrMap<V>`：链式哈希，FNV-1a，负载因子 0.75，用于名称索引
- `ds::sha256Hex`：自实现标准 SHA-256，用于 F15 的 `sha256(salt + password)` 口令校验
- `ds::Bitmap`：64 位字数组，AND / OR / 差集 / 计数 / 遍历置位；类别过滤与关键字求交
- `ds::Graph`：head/next/to 三数组的邻接表，边带 `vehMask`（步行/自行车/电瓶车）、`cong` 拥挤度、`roadType`
- `ds::topK`：**小顶堆只维护 K 个**，不做全排序（计划书 5.1）
- `ds::route`：Dijkstra，支持交通方式掩码、距离/时间两种权重、`maxDist` 截断
- `ds::RoadTimeProfile` + `ds::routeTime` / `ds::routeMixed`（F6/F7）：时变 Dijkstra（按到达时间推进时间片）、
  多交通状态图 `(顶点, 方式)`（步行/自行车/电瓶车 + 换乘边；站点 POI 17 约束电瓶车上下车，默认上车即走）
- `ds::tspSolve` / `TourResult`（F8）：全排列（n≤8）、Held-Karp（n≤14）、分支限界（n≤18，3M 节点上限）、
  最近邻 + 2-opt；通用 n×n 代价矩阵（起点 0 + 目标 1..n-1）；支持最优/下界 gap；`AppService::tour` 以真实路网时间矩阵驱动
- `ds::DiaryIndex`（F10/F11）：标题哈希（同名取最新）+ 字节 bigram 倒排（标题+正文，大小写不敏感，增删时同步维护倒排）
- `ds::huffmanCompress` / `huffmanDecompress` + Base64（F13）：静态语料 Huffman 表 / 自适应树 / 原文三种载荷自动取最小；
  静态表省掉短日记的树头开销，日记正文压缩到约 76–79%；`Base64` 后写入 `comp` 字段
- `ds::SceneIndex`（**新**）：名称哈希（完全匹配）、UTF-8 前缀 Trie、名称字节 bigram 倒排（子串检索）、
  类别位图、8 个兴趣位图；多关键字空格分隔按 AND 求交；候选集上再做 top-K；支持综合 / 热度 / 评分三种排序键（F4）。**查询不再扫描全表**
- `AppService`：名称/类别/关键字搜索（`search` / `searchSort`）、周边设施（截断 Dijkstra + 距离堆 + 类别过滤，F9）、
 兴趣推荐（`recommend` / `recommendByMask`，兴趣 ∩ 类别 + 评分/热度 top-K，F1）、
  动态热度（`bumpHeat` 内存加热度 + 版本号使推荐缓存惰性重算，F2）、三种方式的路线、
  时变/混合路线（`routeTime(scene, from, to, mode=0..3, departSlice)`，F6/F7）、
  多点闭环（`tour(scene, fromNode, targets, mode, departSlice, algorithm=0..4)`，F8；targets 为 POI 下标，
  返回访问顺序/完整路径/总里程/总时间/算法/gap）、
  旅游日记（F10–F14）：`findDiaryByName` 精确标题、`searchDiaries` 全文检索、`listDiaries` 目的地/热度/评分排序、
  `recommendDiaries` 兴趣 ∩ 日记标签 + 评分/热度推荐、`addDiary` / `updateDiary` / `deleteDiary`（本人或 admin 权限）、
  `rateDiary` / `viewDiary`、`compressAllDiaries` / `decompressDiary`、`importMedia`、
  登录/注册（`login` / `registerUser`：StrMap 查账号 + 盐 + SHA-256；连续失败 5 次锁 30 秒；注册追加 users.csv，F15）

**界面**（自绘，无第三方 UI 库）
- 全屏地图画布：拖拽平移、滚轮缩放（以光标为锚点）、平滑缩放动画、点选/悬停
- 底图：真实建筑轮廓（OSM 多边形）/ 绿地 / 水面 / 校园面域 / 步行广场 / 白色道路（含描边）、路线（白描边；步行蓝 / 自行车绿 / 电瓶车橙分段着色）
- POI：类别配色圆点、**真实楼宇轮廓 + 名称**（放得下才画，自动避让）、选中水滴针、悬停放大
- 顶部：品牌 + 场景切换（210 项，可搜索、可滚动）、账号 chip（未登录 / 当前用户名）、搜索框（实时结果列表）、7 个类别 chip、排序按钮（综合/热度/评分）、推荐入口、多点入口、日记入口、**小助手入口**
- 左下：POI 详情卡（评分/热度/步行距离）+「到这里」「周边」「点赞」（周边面板支持类别下拉/输入类别名过滤）
- 推荐面板：兴趣可多选（登录后默认取当前用户的兴趣，未登录为全部兴趣），候选 = 兴趣 ∩ 当前类别，按评分+热度取 Top 10；点赞 +100 热度后重开面板会按新热度刷新
- 登录 / 注册对话框：用户名 + 密码；可退出登录/切换账号；注册可选 8 个兴趣并自动登录；当前用户与角色显示在账号 chip / 对话框中
- 底部：路线卡（步行/自行车/电瓶车/混合切换、出发时段 96 片下拉、里程、路上时间、逐段拥挤度、查看高亮路线；不提供实时定位/逐向导航）；出路线时自动把整条线框进视口
- 多点闭环卡：地图上多选目标（编号标记）、列表拖动排序/双击或“移除”删除、算法/方式/出发时段选择、规划按钮、访问顺序与总览（里程/时间/最优解或 gap）；可与单目标路线互切
- 旅游日记窗口（F10–F14）：左侧日记列表 + 右侧详情；支持全文/标题精确检索、目的地/热度/评分排序、“推荐”Top 10、“我的日记”、写日记/编辑/删除（本人或 admin）、1–5 分评分、本机存档比例与校验存档、媒体缩略图
- 写日记编辑器：标题、210 场景目的地下拉、8 个兴趣标签、图片/视频导入（复制到 `data/media/`）、多行正文
- AIGC 旅游动画窗口：外部模型可配置生成分镜字幕；无 key/失败时本地兜底——用正文句子 + `data/media/` 图片 + Qt 渐变/Ken Burns 动画播放 4 帧左右的分镜；可暂停/重播
- 行迹小助手对话框：一句话输入 + 示例 + 解析结果（场景、方式、时间、目标/推荐说明、路线统计）；可一键「在地图上打开这条路线」；多目标自动进入 F8 多点闭环
- 右侧：图层（4 个开关）、定位、放大、缩小；左下比例尺；右下 OSM 署名

**交互**：点击 POI 或搜索结果 → 详情卡；「到这里」→ 出路线；「周边」→ 300 米内设施按图距离排序，
面板内可按类别过滤或直接输入类别名（如“洗手间”“咖啡”）；顶部排序按钮切换搜索结果的综合/热度/评分排序；
「推荐」→ 兴趣 Top 10（勾选兴趣会即时重排）→ 点结果看详情 →「点赞」增加热度 → 再开推荐按新热度重算；
点左上角账号 chip（未登录 / 用户名）→ 登录 / 注册 / 退出登录；登录后推荐默认使用该用户的兴趣；
「到这里」后可在路线卡切换方式（含“混合”）与出发时段（96 个 15 分钟片）；混合路线按方式分段着色并显示
“步行 → 电瓶车 → 步行”等分段与逐段拥挤度（单方式显示该方式全程拥挤度范围/均值）；
点顶部「多点」进入闭环模式：在地图上点 POI 加入/取消目标（最多 8 个），在卡片里拖动排序、选算法/方式/出发时段后点「规划闭环」，
地图显示编号与闭环路线、卡片显示顺序与总览；再点「多点」或关闭卡片即退出，回到单目标路线模式；
点顶部「日记」进入旅游日记：未登录可浏览/搜索/看动画；登录后可写日记、评分、管理自己的日记（admin 可管理全部）；
点顶部「小助手」，输入 `上午10点步行去颐和园佛香阁` 或 `颐和园半日游，推荐三个必去景点`，核对解析结果后点「在地图上打开这条路线」；也支持 `骑车逛清华，找一家咖啡馆`。助手只做本地意图解析与调用现有 `routeTime` / `tour`，不改变路线算法。
搜索框支持全文/标题精确切换，排序支持目的地/热度/评分，点「推荐」按当前用户兴趣（未登录按热度/评分）出 Top 10；
日记详情可「预览旅游动画」「校验存档」；「本机存档」为全部日记补压缩备份；
类别 chip 过滤；场景切换；Esc/点击空白处收起弹层（弹层在点击地图时收起）。

**调试开关**（做文档截图用，不影响正常使用）

```powershell
.\build\travel.exe --shot out.png --demo            # 选中“最远建筑”并画路线
.\build\travel.exe --shot out.png --demo --mode 1   # 自行车（0 步行 / 1 自行车 / 2 电瓶车 / 3 混合）
.\build\travel.exe --shot out.png --scene 1 --route-poi 6 --mode 0 --depart 40   # F6：颐和园 10:00 步行（--depart 0..95 = ×15 分钟）
.\build\travel.exe --shot out.png --scene 1 --route-poi 6 --mode 3 --depart 40   # F7：混合方式（路线卡分段拥挤度 + 分段着色）
.\build\travel.exe --shot out.png --scene 1 --tour-pois 1,2,6 --mode 0 --depart 40   # F8：多点闭环（--tour-pois 为 0-based POI 下标）
.\build\travel.exe --shot out.png --scene 1 --tour-pois 1,2,6 --mode 3 --depart 40   # 混合方式多点闭环
.\build\travel.exe --shot out.png --demo-user 1 --diary --diary-id 1   # 旅游日记（选中 1 号；--demo-user 模拟登录）
.\build\travel.exe --shot out.png --demo-user 1 --diary --diary-mode 1 --diary-query 颐和园   # 全文检索
.\build\travel.exe --shot out.png --demo-user 1 --diary --diary-mode 2 --diary-query 昆明湖边的十七孔桥日落   # 标题精确
.\build\travel.exe --shot out.png --demo-user 1 --diary --diary-mode 3   # 日记推荐
.\build\travel.exe --shot out.png --demo-user 1 --diary-new   # 写日记编辑器
.\build\travel.exe --shot out.png --demo-user 1 --diary-aigc --diary-id 1   # 本地兜底旅游动画
.\build\travel.exe --shot out.png --diary-aigc --diary-id 1 --shot-delay 4300   # 截动画第 2 帧（图片 + Ken Burns）
.\build\travel.exe --shot out.png --search 咖啡      # 搜索下拉
.\build\travel.exe --shot out.png --search 楼 --sort 1   # 搜索排序（0 综合 / 1 热度 / 2 评分）
.\build\travel.exe --shot out.png --scene 178 --nearby --nearby-poi 45 --nearby-cat 5  # 周边面板 + 类别过滤
.\build\travel.exe --shot out.png --scene 178 --recommend --demo-user 1  # 推荐面板（模拟登录第 1 个用户）
.\build\travel.exe --login                              # 手动打开登录对话框（不与 --shot 同用）
.\build\travel.exe --login --register                   # 手动打开注册页
.\build\travel.exe --check-load                         # 只检查数据能否装载；退出码 0 成功 / 2 失败（打包冒烟测试用）
.\build\travel.exe --shot out.png --layers          # 图层面板
.\build\travel.exe --shot out.png --scene 178 --demo  # 切到第 178 个场景（1-based）
.\build\travel.exe --shot out.png --scene-menu --scene-query 大学   # 场景菜单 + 搜索词
.\build\travel.exe --shot out.png --assistant "上午10点步行去颐和园佛香阁"   # 一句话小助手对话框
.\build\travel.exe --shot out.png --assistant "颐和园半日游，推荐三个必去景点" --assistant-apply   # 直接应用推荐闭环
```

**AIGC 旅游动画（外部接口 + 本地兜底）**

- 界面入口：日记详情 →「预览旅游动画」；启动后自动播放 4 帧左右分镜（封面 → 日记图片 Ken Burns → 文字摘录 → 结尾），
  支持暂停/继续、重播、关闭；无媒体时用正文句子生成纯文字分镜。
- 外部模型配置（环境变量，均可选）：
  - `TRAILWISE_AIGC_ENDPOINT`：HTTP POST 地址；`TRAILWISE_AIGC_KEY`：Bearer token；`TRAILWISE_AIGC_MODEL`：模型名（默认 `trailwise-remote`）。
  - 请求 JSON：`{model, prompt, diary:{title, scene, text}}`；期望响应 `{"captions":["…","…"]}`（也接受 `{"frames":[{"caption":"…"}]}` 或 `{"text":"…"}`）。
  - 外部模型生成的是**分镜字幕**，画面由本地 Qt 用日记图片/渐变渲染（因此无 key 也能演示）。
- 兜底：未配置 endpoint/key、请求超时（6 秒）、网络错误、非 2xx、响应无 captions 时，全部回退本地分镜；状态栏显示来源与原因。
- 日志：运行时追加 `data/aigc_log.csv`（time,diaryId,provider,usedRemote,status）；人读记录见 [docs/llm-log/AIGC.md](docs/llm-log/AIGC.md)。
- 已用本地 mock HTTP 服务验证外部分支：返回 4 条 captions，状态显示“来源：外部模型 mock-travel-v1”，`usedRemote=1`；
  真实外部模型因当前环境没有 key 未实际调用（详见 llm-log）。

**行迹小助手（提高项：一句话规划路线）**

- 入口：顶部「小助手」；输入一句话，点「帮我规划」。支持省略场景（沿用当前场景）、场景简称（如 `清华`、`北大`、`北邮`）、
  步行/自行车/电瓶车/混合、`10:00` / `上午10点` / `下午3点` / `10点半` 等时间、点名 1 个或多个 POI（多个自动走 F8 多点闭环）、
  类别词（咖啡/洗手间/食堂/图书馆/停车场等）和推荐意图（“半日游”“推荐三个必去景点”）。
- 解析结果先在对话框展示：场景、方式、出发时间、目标列表、里程/时间；多点会显示 TSP 访问顺序。点「在地图上打开这条路线」才应用，
  避免输入被误解时直接跳转；应用后复用现有路线卡/多点闭环卡和地图高亮。
- 核心本地解析在 `include/service/AiAssistant.h`、`src/service/AiAssistant.cpp`，纯本地、确定性、离线可用（规则式，不是 LLM）。
- **在线真 AI（可选）**：`src/ui/AssistantDialog.cpp` 在勾选「在线 AI」且配置 DeepSeek key 时，把用户原话 + 当前场景候选景点发给 DeepSeek（OpenAI 兼容 `/chat/completions`），让模型输出场景内真实 POI、方式、出发时间与 ≤80 字解释；程序再用白名单校验 POI、按用户“一个/三个/半日游”约束数量，并复用现有 `routeTime` / `tour` 计算真实路线。模型不直接算路线。
- 配置：把 `ai_config.example.json` 复制为 `%APPDATA%\TrailWise\ai_config.json` 并填 key；也支持环境变量 `TRAILWISE_AI_KEY` / `TRAILWISE_AI_BASE_URL` / `TRAILWISE_AI_MODEL`。`TRAILWISE_AI_OFFLINE=1` 强制离线。**key 不入库**（`.gitignore` 已忽略 `ai_config.json`）。
- 回退：未配置 key、离线、20 秒超时、网络/HTTP 错误、JSON 无可用 POI 时，全部自动回退本地规则解析，并在“解析来源”行说明原因。
- 截图：`docs/shot_assistant_online.png`（DeepSeek 在线）、`docs/shot_assistant_offline.png`（本地离线）、`docs/shot_assistant_fallback.png`（在线失败回退）、`docs/shot_assistant_one.png`（“一个”单点约束）。

## 数据格式（`data/*.csv`，UTF-8）

| 文件 | 列 |
| --- | --- |
| `scenes.csv` | `id,name,type,startNode,heat,rating,viewMinX,viewMinY,viewMaxX,viewMaxY`（后 4 列是初始视野） |
| `nodes.csv` | `id,sceneId,x,y,kind`（全局节点 id；`startNode` 也是全局 id，装载时换算成场景内下标） |
| `edges.csv` | `sceneId,from,to,len,v0,cong,vehMask,roadType`（双向道路写两条有向边） |
| `poi.csv` | `id,sceneId,name,cat,x,y,heat,rating,tags,nodeId,w,h` |
| `footprints.csv` | `poiId,x1,y1,x2,y2,…`（真实建筑轮廓，一个 POI 一行） |
| `areas.csv` | `sceneId,kind,x1,y1,x2,y2,…`（1 绿地 2 水面 3 运动场 4 普通楼宇 5 校园/园区 6 步行广场） |
| `users.csv` | `id,name,salt,hash,interests,role`（至少 10 个账号；当前 12 个；`hash = sha256(salt + 初始密码)`；初始密码见 [docs/测试账号.md](docs/测试账号.md)） |
| `congestion.csv` | `sceneId,roadType,slice,factor`（F6 时变拥挤度：210 场景 × 3 道路类型 × 96 个 15 分钟片） |
| `diaries.csv` | `id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp`（`tags` 为 8 位兴趣掩码；`comp` 为 Huffman+Base64 存档，可空） |

`cat` 分类号：1 景点 / 2 教学楼 / 3 办公楼 / 4 宿舍楼 / 5 食堂 / 6 超市 / 7 咖啡 / 8 洗手间 / 9 图书馆 /
10 运动场 / 11 校门 / 12 快递 / 13 停车点 / 14 医务室 / 15 打印店 / 16 游客服务 / 17 乘车点 / 18 码头 /
19 银行 / 20 住宿 / 21 加油站 / 22 邮局。

`Poi.tags` 是 8 位兴趣掩码（0..255；0 表示纯服务设施，不参与推荐）：
`1 历史人文 / 2 自然风光 / 4 美食 / 8 购物 / 16 休闲娱乐 / 32 运动健身 / 64 校园学习 / 128 摄影打卡`。
`users.csv` 的 `interests` 列用分号分隔兴趣名（也兼容类别名，如“食堂”“咖啡”“图书馆”），
由 `ds::interestMaskFromText` 解析；当前 12 个账号覆盖全部 8 个兴趣位。
登录时用 `name` + 口令调用 `AppService::login`（StrMap 查账号，比较 `sha256(salt + password)` 与 `hash`）；
连续 5 次失败锁定该账号 30 秒。注册（`registerUser`）要求用户名唯一、密码 ≥ 6 位，随机 16 位 salt，
并把新行追加到 `data/users.csv`（不存明文）；成功后自动登录。角色 `admin/user` 已入库；日记的编辑/删除权限已接入：
本人或 `admin` 可操作。

`diaries.csv` 是 F10–F14 的种子日记（24 条，作者来自 users.csv、目的地来自 scenes.csv）：`heat` 为浏览量，`scoreSum/scoreCnt`
为评分累计与次数（平均分 = 两者相除），`media` 为分号分隔的相对路径（图片/视频只存路径，实际文件在 `data/media/`），
`tags` 为 8 位兴趣掩码（与 `Poi.tags` 同一套位），`comp` 为正文的 Huffman + Base64 存档（种子已写入；为空时应用加载时按需计算，
点“压缩存档”或保存/评分时写回；重跑 `make_diaries.py` 会保留未改正文的旧 comp）。正文里的真实换行在 CSV 内转义为 `\n`，读取时还原；
标题可含逗号/引号（CSV 引号转义）。
种子数据由 `tools/make_diaries.py` 生成（24 条 + 4 张示例图）。

`congestion.csv` 的 `factor` 是通行效率系数（越小越拥挤，范围约 0.48–1.0）；实际速度 =
`v0 × 基础 cong × factor × 方式倍率`，有效拥挤度夹到 0.2–1.0。`tools/build_congestion.py` 按场景类型生成日曲线
（校园：早/午/晚三个高峰；景区：白天游客高峰），每个场景加 ±1.5 小时相位偏移和 ±0.02 噪声，固定种子可复现。
主路（roadType=1）高峰降速最明显，步道次之，台阶/窄巷最小；不逐边存 96 个数。

**真实数据来源**：`tools/fetch_osm.py` 用 Overpass API 抓 bbox 内的 OSM 要素，转成本地米制坐标（等距圆柱投影，以场景中心为原点，`y` 向下），
输出到 `data_templates/`；`tools/build_scenes.py` 按 `tools/scenes_meta_*.csv` 把模板实例化为 210 个场景写到 `data/`；
`tools/build_congestion.py` 再生成 `data/congestion.csv`；`tools/make_diaries.py` 生成 `data/diaries.csv` 和 `data/media/`。

> **起点修正（F8 前置）**：颐和园模板原起点在 OSM 单行门道上（起点 SCC 只有 1 个节点，能进园但回不到起点），
> 闭环绕不回“我的位置”。已把起点改到最近的**主强连通分量**节点（约 18 m），并同步更新 21 个颐和园模板实例；
> `fetch_osm.py` 也加入了起点 SCC 检查，重新抓取不会退回。受此影响，颐和园起点到 POI 的可达数由 105/108 变为 103/108。

> 历史对照：以下 7 套模板/210 实例化流程保留；当前 `data/` 已切换为 210 张独立地图（见「210 张独立真实地图」）。

当前模板（7 套，`check_scenes.py --templates` 全部 PASS）：

| 模板 | 类型 | 节点 | 有向边 | POI | 建筑 | 服务设施（种类） |
| --- | --- | --- | --- | --- | --- | --- |
| 北邮西土城校区 | 校园 | 1115 | 2394 | 151 | 88 | 63（17 种） |
| 颐和园 | 景区 | 2885 | 5898 | 108 | 48 | 60（12 种） |
| 圆明园 | 景区 | 6294 | 13051 | 330 | 119 | 211（18 种） |
| 天坛公园 | 景区 | 3511 | 7665 | 136 | 47 | 89（14 种） |
| 清华大学 | 校园 | 6740 | 14993 | 948 | 434 | 514（20 种） |
| 奥林匹克森林公园 | 景区 | 9744 | 18785 | 210 | 58 | 152（14 种） |
| 北海公园 | 景区 | 1222 | 2377 | 122 | 44 | 78（13 种） |

- 210 个场景（`data/`，2026-12-22 起为独立地图版）：**1,034,868 节点、2,068,007 有向边、28,644 POI、69,144 面域、7,618 轮廓**；CSV 约 125 MB（含媒体约 127 MB；congestion.csv 60480 行、diaries.csv 24 行、media 4 张图）。
- 数据由 `maps/<owner>/<id>/`（210 张，每张 5 CSV + meta + qa）经 `python tools/merge_maps.py --out data_new --apply` 合并、`tools/build_congestion.py` 重算拥挤度；合并时剔除 41 条孤立 footprint。
- `python tools/check_scenes.py` 总体 PASS（210/210、用户 12 ≥ 10、tags 合法、拥挤度 60480 行、日记 24 条）；`test_core` **1671 项通过 / 0 失败**。
- 210 张独立地图全部通过（新建筑口径：具名建筑 POI + `areas.csv` 的 `kind=4` 无名真实建筑）；无重复 bbox；闭 70/70、王 70/70、石 70/70（含 7 张原模板归档）。
- 旧的 7 套模板/`data_templates/`/`fetch_osm.py`/`build_scenes.py`/`assign_templates.py` 保留作历史对照与回归；**当前 `data/` 不再由模板实例化生成**。
- 性能：新数据启动约 14 秒；`test_core`（1671 项）约 30–85 秒（含 5 次全量装载）；E11 单独运行进程工作集约 221.5 MB。
- 只改 `data/` 不改代码时，CMake POST_BUILD 不会触发；跑界面前记得同步 `build/data`、`dist/data`（本次已同步）。

抓取要点（踩过的坑都写进脚本注释和 `docs/decision-log.md`）：
- Overpass 要用 `out geom;`（不是 `out geom tags;`，后者不返回 way 的 `nodes`，会把路网全部丢掉）。
- 同一个 OSM 节点被多条路共享才构成路口；简化时**必须保留共享节点**，否则拓扑被切断。现在不简化，节点数也完全可接受。
- 起点/POI 的 `nearest_node` 可能落在孤立的小连通分量上（园外绿道与园内步道在 OSM 里未必相连），
  因此统一**吸附到“包含 POI 最多的主连通分量”**。
- F8 闭环还要求起点能回到自己：若起点落在单向门道（SCC 很小），`fetch_osm.py` 会改选最近的大 SCC 节点；
  颐和园模板已按此修正（见上面的“起点修正”）。
- 同名且相距 60m 内的 POI 去重（OSM 里同一设施常同时有 node 和 way）。

## UI 设计语言（抄高德/腾讯地图的三条原则）

1. **地图永远是主角**：卡片只浮在四角，不占满屏；底图饱和度压到最低（`#F4F6F9` 底 + 白路 + 浅灰楼宇）。
2. **一种主色**：`#1677FF` 只用于「选中、路线、主按钮、开关打开」，其他全是中性灰阶。
3. **层次靠阴影和圆角**：卡片 16px 圆角、1px `#E5E8EF` 描边、`blur 28 / dy 8 / alpha 34` 的柔和投影；
   按钮 44px 圆形、chip 32px 胶囊。

| Token | 值 | 用途 |
| --- | --- | --- |
| `accent` | `#1677FF` | 路线、选中、主按钮 |
| `ink` / `ink2` / `muted` | `#1D2129` / `#4E5969` / `#86909C` | 正文 / 次要 / 辅助 |
| `line` | `#E5E8EF` | 描边 |
| `canvas` | `#F4F6F9` | 地图底色 |
| 字体 | Microsoft YaHei UI | 正文 13px，标题 15–20px，小字 11–12px |

## 210 张独立真实地图（已完成，2026-12-22）

> 已完成：**210/210 张独立地图**已生成并合并进 `main`；`data/` 已切换为独立地图版；`tools/merge_maps.py` 合并，`tools/build_congestion.py` 重算，`check_scenes.py` PASS，`test_core` 1671 PASS。详见 `docs/decision-log.md` D30–D36。

- 分配：闭 001–070、石 071–140、王 141–210（每人 70；校园 105 / 景区 105；原 7 套模板对应的 7 个场景直接归档）。工作表：`work/assign_{bi,shi,wang}.csv`；总表 `work/scene_work_210.csv`；规则 `maps/README.md`、`work/README.md`。
- 建筑口径（2026-12-22 更新）：建筑 = 具名建筑 POI（`footprints`）+ `areas.csv` 中 `kind=4` 的无名真实建筑面域（互斥、不重复计），见 D30。
- 结果：**210/210 通过/归档**（闭 70、王 70、石 70；含 4 张换点 D32、王侧校区精度 D35、石侧 33 张收尾与 bbox 去重 D33）；重复 bbox = 0。
- 合并：`tools/merge_maps.py` 把 210 张本地 id 图映射为全局 id 的 `scenes/nodes/edges/poi/areas/footprints`，保留 `users/diaries/media`，`build_congestion.py` 重算 210 场景拥挤度；旧 `data/` 备份在 `数据结构/map_cache/data_before_independent/`。
- 规模与验证见上文“数据规模”；进度快照：`work/progress_1222.md`。

## Apple 风格界面改造（2026-12-28，D47）

- 视觉：暖白 `#FAFAF9` 底、暖灰侧栏 `#F3F3F1`、纯白卡片、`#242424` 柔和黑、`#747474` 次级灰、`#E8E8E6` 细分割线；主色 `#3478F6`，鼠尾草绿 `#68A68D`，柔和橙 `#F2A65A`，选中 `#EAF2FF`。
- 布局：**不加左侧栏**（用户反馈侧栏挡地图后已移除）；保留顶部搜索/筛选/路线/推荐/多点/日记/助手/跨场景导航，地图全宽显示。
- 控件：卡片圆角 18、阴影更轻；搜索框 16 圆角；按钮/胶囊统一低饱和蓝与暖灰 hover；品牌升级为「行迹 TrailWise」双行；地图水/绿/路网色改暖调低饱和（Apple Maps 感）；主程序启用 Fusion + 暖白 Palette。
- 对话框：小助手、跨场景导航、日记、AIGC、登录统一暖白/蓝绿橙配色；关键截图：`docs/shot_apple_main.png`（默认入口大地图）、`docs/shot_apple_scene.png`（颐和园）、`docs/shot_apple_world.png`（跨场景导航）、`docs/shot_apple_assistant.png`（小助手离线）。
- 没有引入 Qlementine（需外网拉库/额外构建风险），沿用 Qt Widgets 自绘 + 集中主题变量；未做重型毛玻璃/完整动效（避免拖慢本已较重的 210 场景启动）。
- 验证：`build/travel.exe` 编译成功；`test_core` **1671 pass / 0 fail**；`check_scenes` / `check_world` 不受 UI 改动影响。

## 离线北京大地图与跨场景导航（2026-12-28）

- 入口：**普通启动自动打开**，或点顶部「跨场景导航」；`WorldMapDialog`：离线高德静态底图 + **210 个场景点**（205 个接入路线，5 个远郊展示点：18 司马台、32 松山、101 雾灵山、167 金海湖、168 石林峡；>80 km）。旧入口 MST 层不再默认显示/场景菜单不再列出，仅保留在 `AppService` 测试。
- 数据：`data/world_scenes.csv`、`data/world_edges.csv`、`data/world_bg.png`、`data/world_meta.json`。**运行时完全离线**，不调高德；高德 key 只在 `tools/build_world.py` 构建期用（读 `AMAP_WEB_SERVICE_KEY`，不入库）。
- 路线：205 个核心场景 kNN(k=4)+连通桥接共 513 条场景级边（296 步行 + 217 驾车，构建期高德路线预取，折线精简）；**513 段路网全部以淡蓝线画在底图上**，本次路线粗蓝高亮；Dijkstra 按距离；>8km 按驾车 30km/h 估算耗时并标注。远郊点只展示、不进路线图。
- 操作：可搜索下拉选起点/终点、交换、点标记设为终点、滚轮缩放/拖动/重置；显示距离、预计时间、方式、途经场景；可「进入起点/终点场景」回单场景继续用现有 Dijkstra/TSP/多交通导航。
- 验证：`python tools/check_world.py` → `WORLD CHECK PASS`（210/205/5、连通、5 条路线）；`check_scenes.py` PASS；`test_core` 1671 PASS。截图：`docs/shot_world_route.png`、`shot_world_short.png`、`shot_world_far.png`、`shot_world_main.png`。
- 43 中央美术学院原 bbox 落在 553km 外，已改回北京望京校区 bbox 并重建内部图（bld 290/20、edges 3220、PASS）；数据统计随 43 修正更新为 1,034,868 节点 / 2,068,007 边 / 28,644 POI / 69,144 面域 / 7,618 轮廓。

## 对比实验（E1–E11）

实验程序：`tests/bench/bench_core.cpp`（目标 `bench_core`），原始 CSV 与报告在 [`docs/experiments/`](docs/experiments/README.md)。
一键复现：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_experiments.ps1`（本机全部 11 组约 20 秒，另加数据装载约 10 秒）。

| 编号 | 问题 | 关键结果 | 报告 |
| --- | --- | --- | --- |
| E1 | 排序：冒泡/插入/快排/归并/堆排/std::sort | 20k 时快排 0.94 ms、冒泡 391.9 ms；200k 时快排 10.92 ms、std::sort 9.63 ms；`ds::Vector` 与 `std::vector` 差 2–7% | [E1.md](docs/experiments/E1.md) |
| E2 | top-K：全排序 vs 小顶堆 | 28,644 个 POI 取前 10：全排序 4.39 ms vs top-K 0.035 ms（**125.8×**）；1M 取前 10 约 130×；K 越大优势越小 | [E2.md](docs/experiments/E2.md) |
| E3 | 名称查找：顺序/二分/哈希/Trie/bigram | 28,644 名称：精确 0.067→0.0003 ms（哈希，约 224×），前缀 0.207→0.0013 ms，子串 1.38→0.13 ms；索引内存 0.29–6.63 MB | [E3.md](docs/experiments/E3.md) |
| E4 | 线性选择 vs 二叉堆 Dijkstra | 颐和园/清华：堆比线性快 **56.9–88.5×**（2.35→0.041 ms、4.48→0.051 ms） | [E4.md](docs/experiments/E4.md) |
| E5 | 时间片 8/16/32/96 | 耗时几乎不变（0.037–0.058 ms）；8/16 片到达时间平均误差 5%、最大 12%，32 片 1.6%；96 片仅多 1 KB 表 | [E5.md](docs/experiments/E5.md) |
| E6 | 单层 V vs 混合 3V 状态 | 状态 3×、转移 2.6×、耗时 2.3–3.0×；混合 25/25 可达（单层常不可达），圆明园 5/25 用上电瓶车 | [E6.md](docs/experiments/E6.md) |
| E7 | TSP 四算法规模/质量 | Held-Karp k=14 约 7.1 ms；B&B 在 k≥14 达 3M 节点上限但 k=18 仅 0.22% gap；NN+2-opt 微秒级，20 子集平均 gap 0.06–0.41%、最大 4.26% | [E7.md](docs/experiments/E7.md) |
| E8 | 范围查询：BFS / 截断 Dijkstra / 全图 | 300 m 清华：截断+堆 0.015 ms，全图 0.463 ms，线性选点 1.65 ms；BFS 多返回 482 个节点（跳数≠米制半径） | [E8.md](docs/experiments/E8.md) |
| E9 | 日记全文检索：线性 vs bigram 倒排 | 1 万篇无命中：线性 4.34 ms → 倒排 0.011 ms（402.8×）；常见词倒排 6.46 ms vs 线性 4.42 ms（候选过多时倒排不占优） | [E9.md](docs/experiments/E9.md) |
| E10 | 压缩：无压缩 / Huffman / LZSS | 真实 24 篇：Huffman 3,474 B（1.278×），LZSS 4,697 B（0.945×）；1 MB 长文 LZSS 1.772× 优于 Huffman 1.395×；Base64 存档另 +约 33% | [E10.md](docs/experiments/E10.md) |
| E11 | 多用户并发：1 / 10 / 50 用户 | 1→50 用户吞吐 10.6k→96.0k ops/s（约 9.1×），平均延迟 0.07–0.08 ms，工作集约 247 MB（+0.8 MB） | [E11.md](docs/experiments/E11.md) |

实验口径/限制：
- E5 通过“按桶平均后复制回 96 格”模拟粗时间片，Dijkstra 状态空间不变；衡量的是**时间离散精度**，不是内存/扩展量差异。
- E6 的单层自行车/电瓶车只测“起点/终点就在该方式层”的可行性；混合模式含换乘。E6 的 25 个目标含 5 个站点，用于触发圆明园的电瓶车层。
- E7 的 k=16/18 参考最优由**实验用扩展 Held-Karp**计算（生产 Held-Karp 限制 ≤14）；生产 `TourResult.gap` 在 B&B 截断时相对下界，E7 为评估质量相对精确参考。B&B 3M 节点上限是生产限制。
- E4–E7 本轮在本机重跑并刷新了 CSV/报告；机器从旧报告的 Ryzen 7 8845H 换成了 i5-11400H，绝对耗时随之变化，结论不变。
- E8 的 BFS 是**按跳数**的范围遍历（非米制半径），CSV 标 `correct=0` 并给出 `extra_nodes`，只作对照；生产用截断 Dijkstra。
- E3/E9 的 `mem_mb` 是结构布局估算；E11 的 `mem_mb` 是进程工作集。E11 只覆盖只读查询，登录/写日记/评分/写热度等写路径未做并发测试。
- E10 的 `ms` 列是压缩耗时，`note` 中另有 `decompress_ms`、`raw`、`packed`、`ratio`、`base64`；LZSS 只在基准中实现，不改变生产代码。

## 已知问题 / 下一步（按计划书里程碑）

**报告与交付物（收尾阶段）**
- 报告最终文档：[docs/report/report.doc](docs/report/report.doc)（封面 + 目录 + 8 章 + 7 张截图，Word 统计 22 页；可编辑 `report.docx`、预览 `report.pdf`，生成脚本 `tools/build_report_doc.py` / `build_report_word.ps1`）。内容底稿见 [report-draft.md](docs/report/report-draft.md)。学校官方模板未提供，当前用自制封面；真实姓名/学号提交前核对。
- 用户手册：[docs/用户手册.md](docs/用户手册.md)（可作 `document/` 与报告第 8 章）。
- 小论文草稿：[docs/小论文.md](docs/小论文.md)（≥2 页 A4，待排版定稿）。
- 周报：[docs/weekly/2026-12-16.md](docs/weekly/2026-12-16.md)；5 人真人可用性测试表：[docs/可用性测试.md](docs/可用性测试.md)（待执行）；**AI 启发式走查**：[docs/可用性测试-AI启发式.md](docs/可用性测试-AI启发式.md)（5 个 AI 画像，19 条候选问题；非真人、不替代 5 人测试）；提交包说明见 [docs/report/README.md](docs/report/README.md)。
- 协作提醒：三方 AI 守则已升级 **v1.1**（[完整版](docs/三方AI约束守则.md) / [微信速记版](docs/三方AI约束守则-微信版.md)），本次 E9–E11/文档撞车复盘见 `docs/decision-log.md` D26。
- 仍待办：学校官方模板/真实姓名学号确认、5 人可用性测试、真实 AIGC 多模型对比、最终提交包。

已经踩过并修掉的坑记在 `docs/decision-log.md`，其中若干条值得后来人注意：

1. `moc` 输出路径不能带中文（见上）。
2. 场景的 `startNode` 在 CSV 里是全局节点 id，装载时必须换算成场景内的局部下标，否则会“看起来能用、景区里不可达”。
3. `readLines` 复用缓冲区前必须 `clear()`，否则上一个 CSV 的行会被当成下一个 CSV 的内容解析。
4. 推荐缓存采用「版本号 + 惰性 top-K 重算」，不是增量索引堆；`bumpHeat` 后下一次 `recommend` 才重算。单次「点赞」只 +100 热度，可能不足以改变名次，测试里用大幅改热度验证了刷新逻辑。
5. 推荐面板未登录时默认按全部兴趣（只过滤带兴趣标签的 POI）；登录后默认取当前用户兴趣，仍可临时勾选。口令采用 SHA-256 + 16 位 salt（非 bcrypt/argon2，课程演示用）；登录失败锁定只在内存中，重启清零。
6. 角色 `admin/user` 已入库并随登录会话显示；日记编辑/删除已按「本人或 admin」鉴权（服务层 `canModifyDiary` + 界面禁用/提示），管理员可管理全部日记。
7. F6 出发时段默认 08:00（`departSlice_=32`），可切 96 片；`congestion.csv` 的 factor 是通行效率系数（越小越堵），
   路线卡单方式显示全程拥挤度范围/均值，混合方式按连续同方式分段显示。F7 换乘时间：取/还自行车 30/20 秒、
   上/下电瓶车 60/30 秒（仅站点 POI 17）；默认上车即走，不模拟班次等待。E5/E6 已由 E4–E7 对比实验覆盖。
8. F8 的多点 TSP 以**同一个出发时间片**下两两最短时间为矩阵（计划书的“时间矩阵”口径），总时间是各段矩阵时间之和，
   没有逐腿推进时间片；如需更真实的时变闭环，可在得到顺序后再按顺序重算各腿。`TourResult.order` 返回 POI 下标；
   全排列 ≤8、Held-Karp ≤14、分支限界 ≤18（3M 节点上限，超限会标 `capped` 并返回当前最好解）、最近邻+2-opt 任意规模；
   近似解在 k≤14 时 gap 相对 Held-Karp 最优值，k>14 或分支限界截断时相对下界。
9. 多点界面最多选 8 个目标（保证交互响应）；服务层 `tour` 支持到 18 个。起始点“我的位置”在颐和园已从单向门道修正到
   主 SCC 内约 18 m 处（21 个实例同步），因此颐和园相关路线数字与旧截图不同；`docs/decision-log.md` D21 记录了原因。
10. 实验耗时随本机负载波动约 10–20%；E5 的 40 条样本未出现选路变化，只观察到到达时间误差。E1–E11 均可由
   `tools/run_experiments.ps1` 重跑；E4–E7 本轮按当前机器重跑刷新；E8 的 BFS 只作跳数对照（非米制半径），
   E9 在 1 万篇重复语料上常见词的倒排略慢于线性、稀有词/无命中倒排优势明显，均已在对应报告里说明。
11. 日记：标题精确查找同名取最新一条；全文检索是大小写不敏感的**短语子串**匹配（bigram 倒排 + 逐条子串复核），不切词/不做相关度排序，结果按热度降序；
    推荐按「兴趣 ∩ tags」+ 评分/热度打分（无命中时回退全部）；评分允许重复提交（无“一人一评”存储）；浏览量在打开详情时 +1 并写回 CSV。
12. 压缩：`comp` 字段为「静态 Huffman / 自适应 Huffman / 原文」三者取最小（1 字节模式 + 4 字节长度 + 载荷），短日记压缩到约 78–85%；
    种子 CSV 的 `comp` 可空，加载时按需计算、保存/评分/“压缩存档”时写回；`comp` 损坏可由 `decompressDiary` 报错。
    `comp` 以 Base64 写回 CSV，存储体积约 +33%，且 `diaries.csv` 同时保存正文；若要把磁盘占用真正降下来，应只存二进制压缩载荷（见 E10）。
13. AIGC：外部模型只负责生成分镜字幕（JSON），画面由本地 Qt 渲染；未配置 key 或失败时自动本地兜底。目前**未实际调用真实外部模型**（无 key），
    只用本地 mock HTTP 验证了接口与回退；动画为窗口内播放，不导出 MP4/GIF；媒体只展示图片，视频路径可存储/导入但不参与动画。
14. 日记数据模型在计划书字段上追加 `tags`、`comp` 两列；`data/media/` 与 `diaries.csv` 为本轮新增；`make_diaries.py` 可重建种子，
    用户导入的媒体文件不会被脚本自动清理（只清旧示例图名）。
15. 中文目录下读写数据：`std::ifstream/ofstream` 直接接收 UTF-8 路径在 Windows 上会按 ANSI 代码页解释，含中文的提交目录（`姓名1-姓名2-姓名3`）会“数据装载失败”。
    已改用 `std::filesystem::u8path`（`DataStore.cpp`、`AppService.cpp`），并加 `--check-load` 自检；打包脚本在中文目录下冒烟通过。
16. 核心算法自研：F12/F14 的日记排序/推荐已改用自研二叉堆 / `ds::topK`（`AppService.cpp`），`DiaryIndex` 的 bigram 去重也改用自研堆排序，生产 `src/` 已没有 `std::sort` 调用（CSV 解析中仍用 `std::vector`，属于 I/O 辅助，不是核心算法）。
17. 行迹小助手：**默认本地规则解析（不是 LLM）**；配置 DeepSeek key 且在线时走真实 LLM（输出受候选 POI 白名单校验），无 key/断网/超时自动回退本地规则；路线仍由 `routeTime` / `tour` 计算。支持常见别名、时间/方式/类别关键词和最多 8 个点名 POI；不支持复杂多轮追问。

下一步按计划书顺序：

- [x] 210 个场景（模板实例化 + 场景搜索菜单；7 套模板）
- [x] 7 套真实模板（圆明园 / 天坛 / 清华 / 奥森 / 北海）抓取、体检与均衡分配
- [x] 推荐入口 + 兴趣位图 + 热度动态更新（F1/F2；8 位兴趣掩码、用户兴趣初始化、Top-10、版本号惰性重算、点赞热度）
- [x] 搜索排序策略：综合 / 热度 / 评分（F4）
- [x] 周边类别过滤 + 类别名输入（F9）
- [x] 时变拥挤度（96 时间片）与多交通状态扩展（F6/F7；congestion.csv、时间依赖 Dijkstra、混合状态图、分段着色/拥挤度）
- [x] 多点闭环（F8；全排列 / Held-Karp / 分支限界 / 最近邻+2-opt、gap、多点选点/拖动排序/删除/总览界面）
- [x] E4–E7 对比实验（线性/堆 Dijkstra、8/16/32/96 时间片、状态扩展 V→3V、TSP 四算法规模/质量；`tests/bench/bench_core.cpp` + `docs/experiments/`）
- [x] 日记模块 F10–F14（编辑/浏览/评分、标题哈希、bigram 全文检索、目的地/热度/评分排序、Huffman 压缩、兴趣推荐、本人/admin 权限）
- [x] AIGC 旅游动画（外部 HTTP 接口可配置 + 本地 Qt 动画兜底 + `docs/llm-log/` 记录）
- [x] 行迹小助手：一句话规划路线（可选 DeepSeek 在线 AI + 本地规则回退；单点路线 / 多点 TSP 闭环）
- [x] E1–E3、E8–E11 对比实验（排序/top-K/查找结构/范围查询/全文检索/Huffman-LZSS/并发；报告与原始数据见 `docs/experiments/`）
- [x] 登录 / 注册 / 多用户（F15；12 个账号、salt + SHA-256、失败 5 次锁 30 秒、注册写回 users.csv、按登录用户兴趣推荐）
- [x] 角色权限细化（日记本人/管理员权限）
- [x] 验收走查、PPT 要求对照、提交包脚本与中文路径修复（`docs/acceptance/`、`tools/package_submission.ps1`）
- [x] 11 组对比实验 E1–E11 与报告表汇总；报告 8 章草稿、用户手册、小论文、周报、可用性测试模板
- [x] F12/F14 日记排序/推荐与 DiaryIndex 去重改用自研堆/top-K（`AppService.cpp`、`DiaryIndex.cpp`；D27）
- [ ] 210 张独立真实地图重做（每人 70；`work/` 分配表与 `maps/` 存图规则已就绪，数据待抓取/合并）
- [x] 生成 `docs/report/report.doc`（封面/目录/8 章/7 图；另存 docx/pdf）——官方模板与真实姓名学号提交前确认
- [ ] 5 人可用性测试；最终提交包（含真实姓名/最终报告）
- [ ] 真实大模型/AIGC 接入与多模型对比（需要 API key）
