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

## D15 210 场景管线 + 场景菜单（12/15 晚）

- 背景：按计划书第一阶段，先三人一起把 210 场景搭出来。
- 管线（三份工具）：
  - `tools/fetch_osm.py` 改为只写 `data_templates/`（真实模板），不再直接写 `data/`；模板可复现（缓存 tools/_cache/）。
  - `tools/build_scenes.py`（新）：读 `data_templates/` + `tools/scenes_meta_{bi,shi,wang}.csv`，流式写出 `data/`
    的 210 个场景；场景 id 1..210、全局节点/POI id 重排；场景名/type/heat/rating 来自元数据；
    POI 热度 ×[0.8,1.2]、评分 ±0.2、边拥挤度 ×[0.9,1.1]（种子=场景 id，可复现）。
  - `tools/check_scenes.py` 增加 `--dir` / `--templates` / `--all`；用户数缺失先 WARN（F15 补）。
  - `tools/scenes_meta_*.csv` 先按 type 填入 2 套模板（校园→北邮西土城校区、景区→颐和园）与确定性热度/评分；
    等 5 套新模板抓到后重新分配 template 再跑 build_scenes。
- 模板修复（颐和园原来设施 32/50）：
  - `fetch_osm.py` 收进无名的服务设施节点（厕所/小卖部/礼品店/售票点/游客服务/停车场/咖啡/餐饮/自动售货机…），
    生成通用名（“公共卫生间”等）；
  - 仍不足 50 个/10 种时，沿主连通分量节点补通用设施（模板先达标）。
  - 现模板体检：北邮 88 建筑 / 63 设施（17 种）；颐和园 48 建筑 / 60 设施（12 种），2/2 PASS。
- 生成结果：210 场景、420000 节点、870660 有向边、27195 POI、47985 面域、14280 轮廓；CSV 约 53.4 MB；
  `check_scenes.py` 210 PASS / 0 FAIL（用户 WARN）；冷启动加载约 6 秒（含截图定时 0.9+0.5 秒）。
- 场景菜单：`MainWindow` 的场景面板改为 `QLineEdit` 搜索 + `QScrollArea` 滚动（固定 300×460），
  支持按名称/类型过滤；调试参数新增 `--scene-query <text>`；`--scene N` 仍按 1-based。
- 测试调整：
  - `test_core` 不再假设“只有 2 个场景 / 前两个是校园和景区”，改为按 `meta.type` 找代表场景、检查 210 个场景的硬下限；
  - 修复 testIndex 的 `queries` 跨场景累积 bug（原来测试耗时 37 秒），现在 210 场景 × 114660 组查询 0 差异；
  - 现为 482 项通过、0 失败，耗时约 4.9 秒。
  - 截图按新数据重拍：shots 用场景 178（北京邮电大学(西土城校区)）、场景 1（颐和园）。
- 已知/待办：5 套新模板未抓；`data/` 实际 53 MB，超过计划里 20 MB 的预期目标（模板数据被复制），
  后续可考虑模板共享内存/懒加载；用户数待 F15。

## D16 7 套真实模板齐全 + 210 场景（12/15 晚）

- 背景：计划书第一阶段要 7 套真实模板；原只有北邮、颐和园。
- 新增抓取（`tools/fetch_osm.py` 的 `SCENES`，缓存 scene3..scene7.json）：
  - 圆明园：way 24827108（圆明园遗址公园）
  - 天坛公园：way 24824550
  - 清华大学：relation 7469216（amenity=university）
  - 奥林匹克森林公园：way 33616744
  - 北海公园：way 366464114
- 模板体检（建筑 / 设施（种）/ 边）：北邮 88 / 63(17) / 2394；颐和园 48 / 60(12) / 5898；
  圆明园 119 / 211(18) / 13051；天坛 47 / 89(14) / 7665；清华 434 / 514(20) / 14993；
  奥森 58 / 152(14) / 18785；北海 44 / 78(13) / 2377。7/7 PASS。
- `tools/assign_templates.py --force`：按类型均衡分配（校园 53/52；景区 5×21）；
  与模板同名/有固定别名的场景用对应模板。
- 重新生成 210 场景：906351 节点、1909814 有向边、76325 POI、120325 面域、33868 轮廓；`data/` 118.2 MB；
  `check_scenes.py` 210 PASS / 0 FAIL（用户 WARN）。
- 7 个模板代表场景的可达率实测：北邮 150/151、颐和园 105/108、圆明园 327/330、天坛 135/136、
  清华 946/948、奥森 195/210、北海 122/122。
- 性能：冷启动约 9 秒、内存约 330 MB；`test_core` 482 项通过、约 19 秒。
- 待优化：每个场景复制模板数据导致 `data/` 偏大；后续可做模板共享/懒加载。
  下一步按计划书进入功能线（F1/F2/F4/F9、F6/F7、F15 等）。

## D17 搜索排序策略 + 周边类别过滤（F4 / F9，12/15 晚）

- F4：`SceneIndex::query` 增加 `sortKey`（0 综合 / 1 热度 / 2 评分），`AppService::searchSort` 对外提供；
  UI 顶部新增“综合排序 ▾”按钮循环切换，搜索结果标题显示当前排序键。`search` 保持原行为（sortKey=0）。
- F9：修复 `NearbyHit.poi` 语义——原来存的是全局 POI id，而 UI 按 `sc.pois[h.poi]` 下标访问，
  在非首场景会错位甚至越界；现在统一存场景内下标。新增 `nearby(..., cat, ...)` 重载：
  cat=0 只列服务设施（排除 1–4 类建筑），cat≠0 只返回该类别（允许显式查 1–4 类建筑）。
- 类别名查找：`AppService::categoryForName` 支持完全匹配或前缀匹配（“洗手间”→8，“咖啡”→7，“图书馆”→9）。
- UI 周边面板：300 米内步行距离升序 top6；面板内 QComboBox 可下拉选类别或直接输入类别名回车。
  “周边”按钮默认沿用当前顶部类别 chip。
- 修复 UI 的重复填充问题：面板已显示时，`clearPanel()` 后新加的标题/结果行/筛选行需要显式 `show()`；
  否则 `adjustSize()` 只算到 18 px，排序刷新和连续输入时结果面板会变空。该问题通过日志定位、并截图复测修复。
- 调试开关：`--sort 0/1/2`、`--nearby --nearby-poi N --nearby-cat C`。
- 测试：`test_core` 630 项全过（新增搜索排序有序性、类别名查找、周边局部下标/类别过滤/距离升序），约 29 秒。
- 本轮未改动数据文件；下一步做 F1/F2（推荐 + 兴趣位图 + 动态热度）。

## D18 推荐 F1 + 动态热度 F2 + 12 用户/兴趣标签（12/15 晚）

- 兴趣模型：8 位兴趣掩码 `1 历史人文 / 2 自然风光 / 4 美食 / 8 购物 / 16 休闲娱乐 / 32 运动健身 / 64 校园学习 / 128 摄影打卡`；
  `Poi.tags` 与 `User.interests` 共用同一套位定义（见 `include/store/DataStore.h`）。
- 数据：`fetch_osm.py` 的 `add_poi` 改为按类别 + 名称关键词生成 `tags`（景点按名称判人文/自然/摄影，教学楼/图书馆→校园，
  食堂/咖啡→美食，超市→购物，运动场→运动，游客服务/码头/住宿→休闲，18 码头另加自然，校门/纯服务设施为 0）。
  保留旧版随机 tags 的一次 RNG 抽取，仅用于保持既有 heat/rating 序列不变；重抓模板 + 重生成 210 场景后，
  逐行 CSV 校验非 tags 列 0 行差异。`check_scenes.py` 现在校验 tags 范围并 PASS。
- 用户：新增 `tools/make_users.py` 生成 `data/users.csv`（12 个账号，3 名组员 + 9 个测试账号；覆盖全部 8 个兴趣位；
  `salt` 为 16 位 hex，`hash = sha256(salt + 初始密码)`）；`docs/测试账号.md` 记录登录名与初始密码。
  `check_scenes.py` 用户数 PASS。登录界面与口令校验留给 F15。
- `SceneIndex`：构建 8 个兴趣位图 + `tagged_`（tags!=0）；`interestCandidates(mask, cat)` 先取兴趣并集（mask=0 时取全部带标签），
  再与类别位图求交。
- `AppService`：按计划接口新增 `recommend(scene, userIndex, k)`，另加 `recommendByMask(mask, cat, k)` 供 UI 临时调整兴趣；
  候选 = 兴趣 ∩ 类别，打分 `rating*100 + log10(heat+1)*40`，`topK` 取前 K（默认 10）。
  F2：`bumpHeat(scene, poi, delta)` 仅改内存热度并递增场景版本号；推荐缓存按 `(version, mask, cat, k)` 保存，
  版本不匹配时下一次调用才重算（**版本号 + 惰性 top-K 重算**；不是增量索引堆/分块，README 已注明）。
- UI：顶部“推荐 ▾”打开面板；兴趣 4×2 chip 可多选（默认取 `users.csv` 第 1 个账号的兴趣）；结果行显示 类别·评分·热度；
  点击结果看详情。详情卡新增“点赞”（热度 +100，提示后重新打开推荐即按新热度重算）。
  `--recommend` 调试开关用于截图；`docs/shot_recommend.png`、`docs/shot_nearby.png` 已加入 README。
- 测试：`test_core` 1015 项全过（约 40 秒）。新增覆盖：用户数/兴趣解析（含全角分号、类别名兼容）、兴趣位图与朴素遍历对拍、
  兴趣 ∩ 类别推荐、top-K 成员/有序性、mask=0 只推带标签、无效 userIndex、校园兴趣、动态热度（改 1e9 热度后目标跃居第一，验证缓存失效与重算）。
- 已知限制：点赞 +100 未必立刻改变名次（测试用大幅热度验证刷新）；热度只在内存、重启恢复；推荐默认用第 1 个账号兴趣，
  登录后按用户切换留 F15；本轮起修改数据后记得同步 `build/data` 与 `dist/data`（否则界面读旧数据）。
- 下一步：F6/F7（96 时间片时变、多交通）、F15 登录/用户权限，以及日记线和对比实验。

## D19 登录 / 注册 / 多用户（F15，12/15 晚）

- 口令校验：新增自实现 `ds::sha256Hex`（`include/core/Sha256.h`、`src/core/Sha256.cpp`，测试向量覆盖空串/abc/长句）。
  `users.csv` 保持 `hash = sha256(salt + password)`，salt 为 16 位十六进制，不存明文。
- `AppService`：新增 `login(name, password, err)`（返回用户下标）与 `registerUser(name, password, interests, err)`：
  - 用 `StrMap<int> userIndex_` 按登录名查账号 + 口令散列校验；
  - 连续 5 次输错锁定该账号 30 秒（内存，重启清零）；其他账号不受影响；
  - 注册要求用户名唯一、不含逗号/引号/换行、密码 ≥ 6 位；随机 salt，角色 `user`；新行追加到 `data/users.csv` 并同步内存；
  - 注册成功后由界面自动登录；登录/注册均不写密码日志。
- UI：顶部新增账号 chip（`未登录 ▾` / `闭君耀 ▾`），点击弹 `LoginDialog`：
  - 登录页：用户名、密码、错误提示、登录、注册新账号；当前用户可见“退出登录”；
  - 注册页：用户名、密码、确认密码、8 个兴趣 chip（不选=全部热门）、注册并登录 / 返回登录；
  - 登录成功/退出后重置推荐面板默认兴趣：登录用当前用户 interests，未登录为全部兴趣；推荐标题带用户名；
  - `LoginDialog` 用 `QStackedWidget` 切换登录/注册页，`fitPage()` 按当前页 sizeHint 调高度。
- 调试：`--demo-user N`（模拟登录第 N 个账号，用于截图）；`--login` / `--login --register` 手动打开对话框（不与 `--shot` 同用）。
  用 Windows 屏幕抓取 + 剪贴板/SendKeys 做了端到端点验：登录 `闭君耀 / TrailWise@2026` 后 chip 变“闭君耀”，toast“已登录”；注册“测试新人”自动登录并写回 `build/data/users.csv`；测试后已从源 `data/users.csv` 恢复，源数据仍是 12 个账号。
- 测试：`test_core` 1055 项全过（约 33 秒）。新增 SHA-256 向量、临时最小数据集上的登录/错密码/未知用户/5 次锁定/其他账号不受影响、
  注册校验、注册写盘后重载并用新账号登录、兴趣保留；注册测试只写临时目录，不污染 `data/users.csv`。
- 限制：`admin/user` 角色已入库并展示，但基于角色的内容权限（本人/管理员）随日记 F10–F14 接入；锁定状态不跨进程；SHA-256+盐不是 bcrypt/argon2（课程演示用）。
- 文档：README 增加登录/注册截图、`--demo-user`/`--login` 调试开关；`docs/测试账号.md` 更新登录、失败锁定、注册与测试说明。

## D20 时变最短时间 F6 + 多交通混合 F7（12/15 晚）

- 数据：新增 `tools/build_congestion.py` 生成 `data/congestion.csv`（sceneId,roadType,slice,factor，210 场景 × 3 道路类型 × 96 个 15 分钟片 = 60480 行，约 0.9 MB）。
  - 校园曲线：早 08:00 / 午 12:30 / 晚 18:15 三个高峰；景区曲线：白天 10:00–16:00 游客高峰；
  - 每场景 ±1.5 小时相位偏移 + ±0.02 噪声（固定种子 7000+sid 可复现）；主路受高峰影响最大、步道次之、台阶最小；
  - factor 为通行效率系数（0.485–1.0，越小越堵）；实际速度 = v0 × 基础 cong × factor × 方式倍率，有效拥挤度夹到 0.2–1.0。
  - `check_scenes.py` 新增校验：每场景 3×96 行齐全、无重复、factor∈(0,1]；当前总体 PASS。未改动 edges/poi/nodes 等既有数据。
- 核心：
  - `include/core/Congestion.h`：`RoadTimeProfile`（扁平 3×96，不逐边存）；`SceneData` 增加 `congestion` 字段，`DataStore::load` 读取（缺失时全 1.0，兼容旧数据）。
  - `include/algo/Dijkstra.h`：`RouteResult` 增加 `transferTime` 与逐边 `RouteSegment`（len/time/cong/slice/mode）；旧 `route()` 不填，保持兼容。
  - `include/algo/TimeRoute.h`：
    - F6 `routeTime(...)`：状态仍为顶点，边权按当前累计时间所在时间片取 factor，跨片按到达时间推进，支持 departSlice 0..95（96→0 环绕）；
    - F7 `routeMixed(...)`：状态 `(顶点, 0步行/1自行车/2电瓶车)`；自行车仅走 `vehMask & kBike`、电瓶车仅走 `vehMask & kShuttle` 且只在站点（POI 17 的 nodeId）上下车；换乘：步行↔自行车任意点（30/20s）、步行↔电瓶车仅站点（60/30s）；终点接受步行、自行车、站点电瓶车；默认上车即走，不模拟班次等待；重建时把物理路段与换乘分开，`transferTime = 总时间 - 物理路段用时`。
  - `AppService::routeTime(scene, from, to, mode=0..3, departSlice)`：0/1/2 走 F6，3 走 F7；从场景 POI 17 构建站点表；`modeName(3)` = “混合”。
- UI：
  - 路线卡新增“混合”方式；出发时段 QComboBox（96 项，默认 08:00 / slice 32）；路线卡显示出发时间、总里程/总时间、逐段拥挤度；
  - 单方式：显示该方式全程拥挤度 min–max 与均值；混合方式：按连续同方式聚合为“分段”，显示 `步行 x → 自行车 y → 电瓶车 z…` 与 `换乘约 N 秒`；
  - `MapCanvas::setRoute(nodes, modeBits)` 按方式分段着色：步行蓝、自行车绿、电瓶车橙（白描边）；
  - 调试开关：`--route-poi N`（0-based POI 下标）直接出路线、`--mode 3` 混合、`--depart S`（0..95）；已用 `--scene 1 --route-poi 6` 截图验证：
    - 10:00 步行 2.9 km / 76 分钟，逐段拥挤度 0.44–0.71（均 0.56）；20:00 同目标 3.0 km / 50 分钟，0.64–0.98（均 0.83）；
    - 10:00 混合 3.0 km / 55 分钟，分段 `自行车 0.43 → 步行 0.60 → 自行车 0.47 → 步行 0.57 · 换乘约 100 秒`
      （以上为 D21 修正颐和园起点后的复测数字；旧起点版本曾得到 3.8 km / 100 分钟等值）。
- 测试：`test_core` 1183 项全过。新增小图单测：F6 单边时间片、跨片推进（1800s+3600s）、96 环绕、全 1 因子与静态一致；
  F7 有站点→电瓶车+步行、无站点→自行车+步行（验证站点约束）、混合不劣于纯步行、换乘时间；真实数据集成：同目标 10:00 比 20:00 慢、混合不劣于步行、分段长度和=总长。
- 性能备注：本机当前全量装载约 12–17 秒（多次装载的 test_core 约 70 秒）；用上一提交 f13e699 的 DataStore 对照实测装载 13.4 秒，确认是当前磁盘/安全软件负载，不是本轮代码回归。算法本身：颐和园步行/混合路线各约几十毫秒内。
- 未做：E5（8/16/32/96 片对比）与 E6（状态扩展代价）基准；F8 多点闭环（D21 完成）；默认出发时段为 08:00（可切换）。

## D21 多点闭环 F8 + 颐和园起点修正（12/15 深夜）

- 数据/起点修正（F8 前置，影响全部路线与旧截图）：
  - 颐和园模板原起点在 OSM 单行门道上：`startNode` 的强连通分量只有 1 个节点（能进园、回不到起点），导致任何“回到我的位置”的闭环都不可行，连 `goto POI → 回起点` 都是 `ok=0`。
  - 将模板起点由节点 2159 改为最近的主 SCC 节点 1963（约 18 m），21 个颐和园模板实例同步更新（`data/scenes.csv` 仅 startNode 变化）；`fetch_osm.py` 增加“起点 SCC 明显偏小则改选最近大 SCC 节点”的逻辑，重新抓取不会退回。
  - 影响：颐和园起点到 POI 可达数 105/108 → 103/108；F6/F7 截图与数字更新（见 D20 修订）；其他 6 套模板起点本来就在主 SCC，无需改。
- 核心 `include/algo/Tsp.h`：
  - 通用 n×n 代价矩阵（0=起点，1..n-1=目标）；`TspResult` 返回目标位置顺序、代价、exact/capped/算法/error；`tspLowerBound` 为出边/入边最小和的下界。
  - 四算法：`kTourBrute`（全排列，k≤8）、`kTourHeldKarp`（状态压缩 DP，k≤14，含父指针重建）、`kTourBranchBound`（DFS + 出边/入边松弛下界 + 最近邻上界，k≤18；节点上限 3,000,000，超限标 capped 返回最好解）、`kTourNN2Opt`（最近邻 + 有向 2-opt，每次反转后重算总代价，支持非对称矩阵）。
  - 自动策略：k≤8 全排列 / 9–14 Held-Karp / 15–18 分支限界 / >18 最近邻+2-opt。
- 服务层 `AppService::tour(scene, fromNode, targets, mode, departSlice, algorithm=0..4)`：
  - `targets` 为场景内 POI 下标（1..18 个、不重复、需有 nodeId）；从 `fromNode` 出发回到 `fromNode`；按各段 `routeTime` 构建时间矩阵（mode 0..3，同一个出发片），TSP 求解后按顺序拼接完整 `nodes`/`segments` 与总里程/总时间。
  - `order` 返回访问顺序的 POI 下标；`TourResult` 含 exact/capped/gap/referenceCost/referenceIsOptimal/algorithm/error。
  - gap：精确算法 0；最近邻+2-opt 在 k≤14 时对比 Held-Karp 最优值、k>14 时对比下界；分支限界被节点上限截断时对比下界。
  - 错误处理：空目标、目标重复、POI 无 nodeId、不可达路段、算法规模超限等返回 `ok=false` + 中文 error。
- UI（`MainWindow` + `MapCanvas`）：
  - 顶栏新增可勾选「多点」入口；进入后隐藏单目标路线/详情，显示底部“多点闭环”卡；地图点 POI 加入/取消目标，最多 8 个；`MapCanvas::setTourTargets` 按编号画蓝色圆标；选中目标列表 `QListWidget` 支持 `InternalMove` 拖动排序、双击或「移除」删除；`清空`/`规划闭环`/关闭按钮。
  - 卡内可选算法（自动/全排列/Held-Karp/分支限界/最近邻+2-opt）、方式（步行/自行车/电瓶车/混合）、出发时段（96 片）；规划后列表按访问顺序重排，地图画闭环并按方式分段着色，结果区显示 `方式 · 总里程 · 总时间 · 最优解/gap`、实际算法与访问顺序。
  - 点「多点」再次或关闭卡片退出，回到单目标路线；`applyScene` 切场景时自动退出并清空。
  - 调试开关：`--tour`（自动选前 3 个景点）、`--tour-pois 1,2,6`（0-based，配合 `--mode/--depart`）。实测截图：
    - 颐和园 3 目标（POI 1/2/6）步行：8.0 km / 205 分钟 / 最优解，顺序 藻鉴堂 → 耳殿 → 芳辉殿；
    - 同目标混合方式：8.2 km / 176 分钟 / 最优解（地图有步行蓝 + 自行车绿分段）。
- 测试：`test_core` 1239 项全过。新增 `testTsp`：非对称 4×4 手工最优 58，四算法对拍；8 目标全排列/Held-Karp/分支限界最优值一致、最近邻+2-opt 不优于最优；规模上限（9 目标全排列报错、15 目标 HK 报错、19 目标 B&B 报错）；自动选择。真实数据集成：3 目标查询顺序含全部目标、闭环回起点、长度和=总长、Held-Karp 成本=全排列、NN gap 参考最优、混合模式闭环、空/重复目标报错。
- 未做/限制：E7（TSP 规模–最优/近似质量–gap）与 E5/E6 基准仍未做；TSP 用同一出发片的时间矩阵，未逐腿推进时间；UI 最多 8 个目标（核心算法支持到 18）；分支限界有 3M 节点上限；`TourResult.order` 是 POI 下标而非 nodeId。
- 下一步：E5/E6/E7 基准 + 日记模块 F10–F14 + AIGC；继续每轮先 fetch 协作方并 push。

## D22 路线线对比实验 E4–E7（12/16 早）

- 新增 `tests/bench/bench_core.cpp`（CMake 目标 `bench_core`，无 Qt，链接 `ds_core`）与 `tools/run_experiments.ps1`（一键编译+运行，写出 `docs/experiments/E4..E7.csv`）；每份报告 `E4.md..E7.md` 按 `TEMPLATE.md` 写，索引 `docs/experiments/README.md`。生产代码未改，仅新增基准目标。
- E4（线性选择 vs 二叉堆）：
  - 10 个 OD/场景 × 3 次，静态步行时间权重，弹出终点即停；线性版仅在基准内实现，权重与 `ds::route` 完全一致（time/length 一致 10/10）。
  - 颐和园 V=2885/E=5898：1.381 ms vs 0.025 ms（55.1×）；清华 V=6740/E=14993：2.807 ms vs 0.046 ms（61.2×）。结论：堆在真实路网上是数量级收益，生产用堆合理。
- E5（时间片 8/16/32/96）：
  - 把 96 片按桶平均后复制回 96 格，保持状态空间不变；颐和园 20 目标 × 08:00/10:00 = 40 路线，96 为参考。
  - 耗时几乎不变（0.027–0.032 ms/路线）；路径变化 0/40；平均绝对时间误差 8 片 4.95%（最大 12.02%）、16 片 5.20%、32 片 1.60%、96 片 0；8/16 片有符号误差为负（高峰被平均掉、时间被低估）。
  - 结论：保留 96 片，额外代价仅 1 KB 表；片数只影响精度，不影响 Dijkstra 顶点状态数/耗时。
- E6（多交通状态 V→3V）：
  - 颐和园+圆明园，25 目标（20 普通 + 5 站点），10:00；单层步行/自行车/电瓶车与混合三层对比。
  - 状态数 3×、转移数约 2.6×、耗时约 2.6–4×：颐和园 0.025→0.066 ms（V 2885→8655，转移 5898→15482）；圆明园 0.157→0.637 ms（V 6294→18882，转移 13051→34771）。
  - 单层自行车/电瓶车常因起点/终点不在该层失败（圆明园 0/25；颐和园 1/25）；混合 25/25。平均时间比纯步行快 10.4%（颐和园）/46.4%（圆明园）；圆明园 5/25 路线实际用电瓶车（平均 119 s）。
  - 结论：3V 状态在 2 万级状态下仍 <1 ms，为了全覆盖与速度收益值得；圆明园样本验证了电瓶车第三层不是摆设。
- E7（TSP 四算法）：
  - 颐和园 18 目标时间矩阵（19×19，342 有向对，构建约 9 ms），k=4..18；全排列 ≤8、Held-Karp ≤14、分支限界 ≤18（3M 节点上限）、最近邻+2-opt。
  - 参考最优：k≤8 全排列、9–14 Held-Karp、16/18 由基准内**扩展 Held-Karp**（仅实验参考，不改变生产 ≤14 限制）。
  - Held-Karp k=14 约 5.6 ms、2.62 MB；全排列 k=8 约 0.2 ms；分支限界 k≤12 可证最优（k=12 约 197 ms），k=14/16/18 达 3M 上限（约 195–229 ms），但 k=14/16 仍为最优、k=18 仅 0.22% gap；最近邻+2-opt 微秒级（0.001–0.015 ms），单实例 k≤16 最优、k=18 差 0.22%。
  - 20 个随机子集（seed=42）质量：NN+2-opt 平均 gap 0.06%（k=8）/0.41%（k=10）/0.17%（k=12）/0.23%（k=14），最大 4.26%，非最优 6–12/20；速度比 Held-Karp 快 2–3 个数量级。
  - 结论：自动策略（brute≤8 / HK≤14 / B&B≤18 / NN>18）合理；B&B 的 3M 节点上限使其在 k≥14 成为 anytime 近似（文档/实验已注明）；如需 16–18 精确最优，需要提高上限或扩展 DP（不在生产范围）。
- 文档：README 新增“对比实验（E4–E7）”小节与限制；`docs/experiments/README.md` 总索引；E4–E7 报告 + CSV；`tools/run_experiments.ps1` 一键复现（本机约 8 秒，另加数据装载）。
- 测试：未改核心算法，`test_core` 仍 1239 项；`bench_core` 已编译通过。数据与 `dist/` 不受影响。
- 下一步：日记模块 F10–F14（哈希精确查找、bigram 倒排、Huffman、排序/推荐/UI）+ AIGC；E1–E3/E8–E11 等其余成员。

## D23 旅游日记 F10–F14 + AIGC 旅游动画（12/16 上午）

- 数据：
  - 新增 `data/diaries.csv`（24 条种子日记，字段 `id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp`）：在计划书字段上追加 `tags`（8 位兴趣掩码，F14 用）和 `comp`（Huffman+Base64 存档，F13 用）；`media` 分号分隔、只存相对路径。
  - 新增 `data/media/` 4 张示例图（`docs/shot_route_f6.png` / `shot_route_mixed.png` / `shot_tour.png` / `shot_tour_mixed.png` 的副本，均为颐和园）；`tools/make_diaries.py` 可重建 24 条 + 图片。
  - CSV 文本里的换行转义为 `\n`、反斜杠转义，标题/正文可含逗号/引号（CSV 引号+双引号转义）；`check_scenes.py` 新增日记体检（24 条、作者/目的地/标签/媒体路径/comp base64 合法）。
- 索引 `include/index/DiaryIndex.h` + `src/index/DiaryIndex.cpp`：
  - F10 标题哈希：`StrMap<Vector<int>>` 标题→多个 id，同名返回最新加入；删除时从 vector 移除，保留更早同名的 id；高频增删测试 200 条添加+删半数后 exact/search 仍一致。
  - F11 全文 bigram：字节 bigram（ASCII 大小写归一），倒排 `StrMap<Vector<int>>`；查询取 bigram 交集，`AppService::searchDiaries` 再做短语子串复核（避免 bigram 交集误报），结果按热度降序。搜索 1 字节/空查询回退全部 id，由调用方复核。
- 压缩 `include/core/Huffman.h` + `src/core/Huffman.cpp`：
  - 格式：`[1 字节模式: 0 自适应树 / 1 静态表 / 2 原文][4 字节小端长度][载荷]`，三者自动取最小，保证空串/单符号/任意二进制字节可往返。
  - 静态表由 24 条日记语料字节频次统计（每字节 ≥1）；静态 Huffman 省掉约 80–100 字节树头，种子日记正文压缩到 **76–79%**（原 228 B → 174 B 等）；自适应树保留作备选，随机构造不佳时退回原文。
  - 自测覆盖：中文/英文/二进制/单符号/长重复串往返、Base64 标准向量、压缩率；`AppService::compressAllDiaries` / `decompressDiary` 校验还原。
- 服务 `AppService`：
  - `load()` 额外加载 `diaries.csv`（缺失时为空）；`addDiary(userId, Diary)` / `updateDiary(actor, id, Diary)` / `deleteDiary(actor, id)`（本人或 admin；`canModifyDiary`）；`findDiaryByName`、`searchDiaries`、`listDiaries`（目的地/热度/评分）、`listUserDiaries`、`recommendDiaries(userIndex, k)`（兴趣 ∩ tags + 评分/热度，复用 F1 打分思路，无命中回退全部）、`rateDiary`（1–5，允许重复提交）、`viewDiary`（heat+1）、`compressAllDiaries`、`decompressDiary`、`importMedia`（复制到 `data/media/`，返回相对路径）。
  - 写回 `diaries.csv`：任何增删改/评分/浏览/压缩存档都会重写；正文转义、comp 写回；种子 `comp` 已由 `compressAllDiaries` 写入，加载时若为空则按需计算并用于展示；`make_diaries.py` 会保留未改正文的旧 comp。
  - 权限：`admin` 可编辑/删除任意日记，普通用户只能改自己的；未登录可浏览/搜索/推荐/AIGC，写日记与评分提示登录。
- UI `include/ui/DiaryDialog.h` + `src/ui/DiaryDialog.cpp`：
  - 顶部“日记”chip（与多点并列）打开旅游日记窗口：搜索（全文/标题精确）、排序（目的地/热度/评分）、推荐、我的日记、压缩存档、写日记；左列表右详情（标题/作者/目的地/日期/评分/热度/标签/图片/正文/Huffman 比例/解压校验/生成动画/编辑/删除/评分）。
  - 写日记/编辑：标题、210 目的地下拉、8 兴趣标签（新建默认取当前用户兴趣）、图片/视频导入、多行正文；保存走 AppService，失败 QMessageBox；本人/admin 权限校验。
  - “我的日记”按当前用户 id 过滤；未登录时提示；推荐按当前用户兴趣 Top 10；全文检索与排序互斥（搜索时排序置灰），结果保持当前选中项。
- AIGC `include/ui/AigcDialog.h` + `src/ui/AigcDialog.cpp`：
  - 外部接口：环境变量 `TRAILWISE_AIGC_ENDPOINT / _KEY / _MODEL`；POST JSON `{model,prompt,diary}`，6 秒超时；响应取 `captions[]`（兼容 `frames[].caption` / `text`）。外部模型只生成分镜字幕，画面由本地 Qt 渲染。
  - 本地兜底：封面（渐变+标题/作者/日期）→ 日记图片（Ken Burns 1.08→1.0 缩放 + 底部暗角 + 字幕）→ 正文摘录/多句文本分镜 → “行迹 · TrailWise”结尾；4 帧左右，底部进度条、暂停/继续、重播、关闭；用 `QElapsedTimer` 以真实时间推进，避免定时器漂移。
  - 状态栏显示来源；未配置/超时/HTTP 失败/无 captions 全部回退。`data/aigc_log.csv` 记录 time,diaryId,provider,usedRemote,status；`docs/llm-log/AIGC.md` 记录 prompt、mock 抓包、真实模型未调用说明；`docs/llm-log/2026-12-16.md` 记录本轮 AI 使用。
  - 已用本地 mock（127.0.0.1:8765，`mock-travel-v1`）验证外部路径：返回 4 条 captions，界面显示“来源：外部模型 mock-travel-v1”，日志 `usedRemote=1`；真实外部模型因无 key 未调用。
- 测试/验证：
  - `test_core` **1456 项通过**：新增 Huffman、DiaryIndex（含高频增删）、日记服务（临时数据目录：加载/精确/全文/排序/推荐/浏览评分/权限/增改删/压缩/媒体导入/重载），以及真实 24 条日记的查找/搜索/排序/推荐/解压检查。
  - `check_scenes.py` 总体 PASS（新增“日记 24 条… PASS”）；`--templates` 仍 PASS。
  - 截图：`docs/shot_diary.png`、`shot_diary_editor.png`、`shot_diary_recommend.png`、`shot_diary_search.png`、`shot_aigc.png`（图片帧）、`shot_aigc_cover.png`、`shot_aigc_remote.png`（mock 外部模型）。
- 已知限制：短日记压缩依赖静态表；评分无“一人一评”去重；全文为短语子串非分词/相关度；推荐只按 tags 兴趣；AIGC 外部模型未真实接入（接口+mock 验证），动画不导出 MP4/GIF，视频媒体只存路径不参与画面；E9/E10/E11 尚未做。
- 下一步：E9（全文线性 vs 倒排）、E10（无压缩/Huffman/LZ77）、E11（10/50 用户并发）；之后报告与用户手册。

## D24 补齐 E1–E3 / E8–E11 对比实验（12/16）

- 背景：D22/D23 已交付 E4–E7 与日记/AIGC；计划书表 5-2 中 E1–E3、E8（排序/top-K/查找/范围查询）和 E9–E11（全文检索/压缩/并发）尚缺，报告第 6 章没有对应数据。用户确认先补这些实验，报告与用户手册稍后。
- 结论：只扩展基准程序与文档，不改生产算法/数据/界面。
  - `tests/bench/bench_core.cpp` 新增 `runE1/runE2/runE3/runE8/runE9/runE10/runE11`，CLI 第 4 个参数支持 `E1..E11`；无参数仍全跑。
  - `CMakeLists.txt`：`bench_core` 链接 `Threads::Threads`（E11 的 `std::thread`）和 Windows `psapi`（E11 读取工作集）；`travel`、`test_core`、`ds_core` 不变。
  - `tools/run_experiments.ps1`：自动探测 `D:\Qt` / `D:\Qtc`，传 `E1..E11` 可只跑一组；脚本改为 UTF-8 BOM，兼容 Windows PowerShell 5。
  - 新增 `docs/experiments/E1/E2/E3/E8/E9/E10/E11.md` 与 CSV，索引改为 E1–E11；E4–E7 在本机重跑并同步更新报告中的绝对耗时。
- 关键设计/口径：
  - E1/E2：计时不含输入复制与校验；快排/堆排/归并均为基准内自研实现，`std::sort` 作对照；E2 的 top-K 直接调用生产 `ds::topK`。
  - E3：在 948/1,000/10,000/76,325 个名称上分别测精确/前缀/子串；`mem_mb` 是按结构布局估算的索引内存（不含公共名称池与类别/兴趣位图）；全库名称池含模板重复名称，结论偏保守。
  - E8：BFS 按跳数（不是米制半径），CSV 中标 `correct=0` 并给出 `extra_nodes`；生产用的截断 Dijkstra+堆与线性选点、全图 Dijkstra 对照。
  - E9：按命中数分“常见词/稀有词/无命中”三类查询；合成 1,000/10,000 篇用真实日记句子拼接，重复度高，故 1 万篇时常见词的倒排 6.92 ms 略慢于线性 5.86 ms；稀有词/无命中倒排优势明显（6.3×/567×）。生产检索不变，优化建议写入 E9 报告。
  - E10：Huffman 用生产 `ds::huffmanCompress`（自适应/静态/原文自动取最小），LZSS 仅基准内实现；`ms` 列是压缩耗时，`decompress_ms`/`ratio`/`base64` 在 note；真实 24 篇 Huffman 3,474 B（1.278×），Base64 后 4,656 B 超过原文 4,440 B，已作为改进点记录（当前 `comp` 是附加存档，`text` 仍在 CSV）。
  - E11：单进程多线程、共享同一 `AppService`、只读操作混合（搜索/路线/周边/日记检索/精确查找），1/10/50 用户；不覆盖登录/写日记/评分/写热度等写路径（当前按单线程界面设计），报告明确标注。
- 验证：`cmake --build build` 通过；`tools/run_experiments.ps1` 全跑 11 组约 20.5 s（另加载数据约 10 s），`E1..E11.csv` 全部 `correct=1`（E8 的 BFS 对照行除外）；`test_core` 1456 项通过；`check_scenes.py` 总体 PASS（210 场景 / 12 用户 / 24 日记 / 60,480 拥挤度行）。
- 影响：不影响 `ds_core`/`travel` 行为；只多一个基准构建依赖（Threads/psapi，仅 bench）；README/TEAM/实验索引同步更新。剩余：报告 8 章正文、用户手册、小论文、最终提交包；AIGC 真实外部模型与多模型对比仍待有 key 后补。

## D25 验收走查、中文路径修复与提交包准备（12/16）

- 背景：用户要求先做“验收走查 + 老师要求对照 + 最终打包准备”，报告/用户手册等队友功能合入后再写。验收中发现：老师要求的提交文件夹名 `姓名1-姓名2-姓名3` 含中文，而 `std::ifstream/ofstream` 直接接收 UTF-8 路径在 Windows 上按 ANSI 解释，导致打包后的 `run.exe` 在中文目录里“数据装载失败：无法打开 .../data/scenes.csv”。
- 修复：`src/store/DataStore.cpp` 的 `readLines`、`src/service/AppService.cpp` 的日记/用户 CSV 读写和 `importMedia` 全部改用 `std::filesystem::u8path`；`src/app/main.cpp` 增加 `--check-load`（数据装载失败退出码 2）。不改 CSV 契约/接口/数据文件。打包脚本先在 ASCII 临时目录完成 `windeployqt`，最后改名成中文提交文件夹。
- 验收：用 `--shot` 自动走查 19 个主流程（场景菜单、搜索/排序/多关键字、推荐、周边、时变/混合路线、多点闭环/混合、图层、日记列表/全文/精确/推荐/新建、AIGC 本地兜底×2），19/19 截图、exit 0、日志为空；截图与记录在 `docs/acceptance/`。登录/注册界面本轮未人工点验（已有截图 + `test_core` 认证用例），列为最终演示前待办。
- 打包：新增 `tools/package_submission.ps1`，按老师格式生成 `report.doc / run.exe / source_code / document`；试跑输出 `D:\dev\release-test\TrailWise-打包测试`（约 300 MB，占位 report、无用户手册，不能直接提交）。最小 PATH、中文目录下 `--check-load` 退出码 0、`--shot` 正常渲染首页。
- 发现的缺口（详见 `docs/acceptance/要求对照表.md`）：
  - F12/F14 日记排序/推荐（`AppService.cpp` 的 `sortDiaryIds`、`recommendDiaries`）和 `DiaryIndex` 去重仍使用 `std::sort`，与“核心算法自己实现”存在合规风险；本轮未改，需负责人决定。
  - AIGC 仍只有本地兜底/外部接口 mock；多模型对比未做。
  - 报告、用户手册、小论文、最终提交包缺失；真实姓名与学校报告表模板未提供。
  - 建筑物未作为独立图顶点（POI 吸附到最近道路节点）、“结果内继续查询”无单独 UI 入口、视频只显示路径/首图不播放、压缩存档 Base64 后可能更大，需在报告解释或改进。
- 验证：`cmake --build build` 通过；`test_core` 1456 项通过；`check_scenes.py` 总体 PASS；验收截图 19 张 + 打包冒烟通过。影响仅数据文件 I/O 路径/调试开关/打包脚本/文档，不改变算法、CSV 列或界面流程。

## D26 合并 E9–E11/文档分叉 + 协作守则 v1.1 + 报告/手册/小论文落地（12/16 下午）

- 背景：12/16 上午队友（Kilikey，15642388582@163.com）直接向 `main` 推了 3 个提交（0f45247 E1–E3/E8/E9–E11、88ba209 中文路径修复 + `--check-load`、0c79cba 验收/打包材料）；我们本地并行完成了另一版 E9–E11（34c0685：`bench_app` + Lz77 + 倒排有序归并）与报告/手册/小论文/周报（f148fd3），两个提交未及时推送。两边从 `edd50ce` 分叉，push 被拒，按三方守则暂停并报告用户。
- 用户确认“按推荐合并”：以远端 0c79cba 为基线，保留队友的 E1–E3/E8/E9–E11、中文路径修复、验收/打包材料；保留我们写的报告/手册/小论文/周报/可用性测试模板，并把报告/小论文里的数字全部对齐到队友同机（i5-11400H）E1–E11 数据（test_core 1456 项）。
- 采用与放弃：
  - 采用：`docs/report/report-draft.md`、`docs/report/README.md`、`docs/用户手册.md`、`docs/小论文.md`、`docs/weekly/2026-12-16.md`、`docs/可用性测试.md`；报告补入 E1–E3/E8/E11 表与 E9 常见词 0.8×、E10 Base64、E11 只读并发等限制。
  - 不并入主干：我们的另一版 E9–E11（`bench_app`/`docs/experiments/E9–E11` 旧版）、`core/Lz77`、`bench_app` 目标；本地备份分支 `backup/local-1216`（未推送）保留，避免与队友同机 E1–E11 数据两套并存。
  - `DiaryIndex` 有序归并优化**本轮未合入主干**：本地实测在 AMD 8845H 上把 E9 1 万篇常见词从线性 5.80 ms/倒排 0.82 ms（优化前队友 i5 为 5.86/6.92 ms），但合入会让已入库 E9 CSV/MD/报告全部失效且混用两台机器。记录为候选改进：下一步在同一台机器重跑 E1–E11 后再单独合入；E9 报告已写明“高频词可优化/有序归并”方向。
- 协作守则升级 **v1.1**（`docs/三方AI约束守则.md`）：新增 0.0 七条硬规则与 13 节微信速记版（先认领/一稿一主、共享文件唯一写者、禁止直接推 main（分支+PR）、2 小时内推送、分叉即停、同机同版本更新数字、队友使用本人 GitHub 账号）；同步 `docs/三方AI约束守则-微信版.md`、README/TEAM 引用；事故复盘与合并记录即本条。
- 验证：合并后 `test_core` **1456 项通过/0 失败**（约 32 s）；`check_scenes.py` 总体 PASS；`travel.exe --check-load` 退出码 0；E1–E11 数据与报告沿用队友同机（i5-11400H）已验收结果，本地未重跑覆盖；`--check-load` 中文目录冒烟沿用队友验收记录。
- 影响：`main` 现在是一份完整成果（E1–E11 + 验收/打包 + 中文路径修复 + 报告 8 章草稿/用户手册/小论文/周报/可用性模板 + 守则 v1.1）；剩余：报告套学校模板、5 人可用性测试、`std::sort` 合规、真实 AIGC 模型对比、最终提交包。

## D27 日记排序/推荐与 bigram 去重去掉 `std::sort`（12/16 晚；合并在 D26 之后）

- 背景：D25 的[要求对照表](acceptance/要求对照表.md)把 F12/F14（`AppService::sortDiaryIds`、`recommendDiaries`）和 `DiaryIndex` bigram 去重使用 `std::sort` 列为“核心算法自研”高风险点。用户要求继续做，优先处理这个扣分风险。
- 改动：
  - `AppService::sortDiaryIds`：把全部 id 压入自研 `ds::Heap`，按原来的“目的地/热度/评分”比较器逐个弹出，等价于一次堆排序；同分/同热度等仍按 id 升序，不改变排序结果。
  - `AppService::recommendDiaries`：不再全排序，改用自研 `ds::topK`（小顶堆维护 K 个）；key 把 id 纳入比较，保持“分数降序、同分 id 升序”。F14 的语义本来就是 Top-K，这也更贴近题目“不必完全排序”的要求。
  - `DiaryIndex::uniqueBigrams`：用自研 `ds::Heap<std::string>` 做升序排序后去重，不再调用 `std::sort`。
- 影响：生产 `src/` 已无 `std::sort` 调用（`tests/bench` 的 `std::sort` 仅作为对照基准，保留）；CSV 解析仍用 `std::vector`，属于 I/O 辅助，不改。
- 验证：`cmake --build build` 通过；`test_core` 1456 项通过；`check_scenes.py` 总体 PASS；重跑 E9/E11 并同步更新 CSV/报告（E9 构建时间因堆排序略增：10k 篇约 263 ms；E11 单跑工作集约 247 MB，吞吐 10.6k→96.0k ops/s，旧版 322 MB 是同一进程连续跑完全部实验后的分配器保活值）；提交包冒烟复验通过。

## D28 提交身份对齐（12/17）

- 用户确认：`15642388582@163.com`（GitHub 上显示为 `Kilikey`）是**王同学**。12/16 的 E1–E3/E8/E9–E11、验收/打包、D27 自研排序等提交均出自王。
- 背景：共用 `Kilikey` GitHub 账号，作者名/邮箱无法区分是谁；已把映射写入 `docs/TEAM.md`。
- 后续：按守则 v1.1 第 0.0 节第 7 条，王/石各自使用本人 GitHub 账号与邮箱提交；石、闭的提交邮箱待补。

## D29 210 张独立真实地图 · 工作分配与存图规则（12/21）

- 背景：用户明确要“真的不一样的 200 个场景”，不再接受 7 套模板复用。按现有 210 个真实场景名（105 景区 + 105 校园，闭/石/王各 70）重做为一图一景。
- 分配（ID 与当前 `data/scenes.csv` 一致，已核对）：**闭 001–070（bi）、石 071–140（shi）、王 141–210（wang）**；分支 `feat/maps-bi/shi/wang`；每人工作表 `work/assign_<code>.csv`；总表 `work/scene_work_210.csv`；生成脚本 `tools/make_work_assign.py`。
- 现有 7 套模板（北邮、颐和园、圆明园、天坛、清华、奥森、北海）在工作表中标为“已有底图待归档”，对应 owner 直接归档验收；其余 203 张需新抓。
- 存图规则（`maps/README.md`）：
  - 每张图 `maps/<owner>/<id>/`：`nodes.csv/edges.csv/poi.csv/areas.csv/footprints.csv`（沿用模板表头与本地 id，`sceneId=id`）+ `meta.json`（见 `maps/_meta_template.json`）+ 可选 `qa.md`。
  - 原始 OSM 不入库：`D:\dev\map_cache\<owner>\<id>.json`（`.gitignore` 加 `map_cache/`）；meta 记录 bbox/start/source/fetchedAt 保证可复现。
  - 预览/截图 `docs/shot_maps/<owner>/<id>.png`；不覆盖现有 `docs/shot_*.png`。
  - 共享只读：`data/**`、`data_templates/**`、`tools/*`、总表/README/docs；只有集成人改；每名 owner 只写自己的 `maps/<owner>/**` + `work/assign_<owner>.csv`。
  - 分支 + PR、2 小时内 push、只 commit 自己的目录；发现冲突立即停（v1.1）；QA 阈值：建筑≥20、设施≥50 且≥10 种、边≥200、起点 SCC、可达率记录。
  - 试点 2 张/人（12/23）→ bbox/抓取（12/25）→ 处理+QA（12/28）→ 合并/`check_scenes`（12/30）；`tools/merge_maps.py` 由集成人补，**merge 前 `data/` 保持 7 模板版本，不影响当前构建**。
- 规模/工期估算（供参考）：200–210 张独立真实 OSM 地图、每张达标，一个人约 10–18 人天（2–3 周），2–3 人并行约 5–8 个工作日；唯一地图数据约 100–150 MB（约为现在 7 套模板的 28 倍），最终 `data/` 约 110–180 MB；最大风险是 200 个真实区域里设施/建筑不达标，需要补/换点。
- 文档：`work/README.md`、`maps/README.md`、`maps/_meta_template.json`、`tools/make_work_assign.py`、`work/owners.csv`、`work/scene_work_210.csv`、`work/assign_*.csv`；README/TEAM 已加链接与待办。

## D30 独立地图建筑口径更新（同意王方案 1；2026-12-22）

- 背景：王在 PR #1（分支 `feat/maps-wang`）提出：当前 QA 只把“有名字的 building”计入建筑；OSM 大量无名真实建筑在 `areas.csv` 的 `kind=4`，未计入。若计入，44 张需补中 29 张可通过（约 55/70）。用户确认同意。
- 回应：集成人已在 PR #1 评论（2026-12-22）同意方案 1，并请王按新口径更新 `maps/wang/**/meta.json`、`qa.md`、`work/assign_wang.csv`、`QA_NOTES.md` 后回复；暂未合并 PR #1。
- 最终口径：**建筑 = 具名建筑 POI（`footprints.csv` 对应 POI）+ `areas.csv` 中 `kind=4` 的无名真实建筑面域**。`fetch_osm.py` 中 named building 进 footprints、其余 building 进 kind=4，互斥，不重复计；设施≥50/≥10 种、边≥200、起点 SCC、可达率不变。
- 实现：
  - `tools/check_scenes.py`：加载 areas，按场景统计 kind=4；输出“建筑 X（具名 A+无名 B）”；模板模式/210 场景检查均使用新口径；当前 `data/` 7 模板 210 场景仍 PASS。
  - `tools/fetch_work_maps.py`：QA 新字段 `buildings`（总数）、`buildings_named`、`buildingAreas`；`tools/recompute_map_qa.py` 用于重算已有地图。
  - `maps/README.md`、`maps/_meta_template.json`、`work/README.md`、`docs/acceptance/要求对照表.md` 同步新口径。
- 闭的结果（bi，`feat/maps-bi-2`）：
  - 重算后 47/70 → 修 bbox/扩点/归档后 **64/70 通过/归档**（2 归档 + 62 通过），68 个地图目录，无重复 bbox；
  - 42 中国政法大学改到学院路校区（OSM way 378420724 附近 bbox），与 60 昌平校区区分；57 北工大通州、43 中央美院、68 北京经济技术职业学院等扩 bbox 后通过；
  - 剩 4 张自然景区需补（18 司马台长城、29 十渡、31 云蒙山、34 潮白河：建筑不足）；2 张 geocode 失败（17 八达岭国家森林公园、66 北京工艺美术职业学院：OSM 无同名/需人工 bbox 或换点）。
- 其他：石仍 2/70（071/106 模板归档）；王 70/70 首轮已生成，待按新口径重算；PR #1 仍开。

## D31 闭的 70 张地图收尾（12/22 晚）

- 17 八达岭国家森林公园：人工 bbox（OSM 八达岭森林公园/八达岭镇周边）→ 通过（bld 262、edges 20205）；18 司马台长城：扩 bbox 后通过（bld 152、edges 4308）。
- 29 十渡、31 云蒙山、34 潮白河：继续扩 bbox（最大到 13–18 km 量级）仍只有 1–6 个建筑；30/31/34 均未过 20；66 北京工艺美术职业学院：OSM 无同名，暂用同址北京市工艺美术技师学院 bbox，仍 0 建筑/74 边；均保留为“需补”，不造假、不静默换名。
- 最终：**66/70 通过/归档**（2 归档 + 64 通过），68 个地图目录，无重复 bbox；42 中国政法大学已改学院路校区（原 60 昌平校区保留），17 八达岭/18 司马台通过；进展见 `work/bi_progress.md`。
- 剩余 4 张自然景区/无 OSM 同名院校需用户决定：放宽自然景区 QA（建筑 ≥5 或按 7 模板口径）+ 66 换点/改名，或保留为待补。
- 王 PR #1 已按新口径回复（两条评论）；王/石进度见 GitHub。

## D32 闭的 4 张地图换点（用户同意；12/22 晚）

- 用户决定：“换点：把 29/31/34 换成城区公园/校区，66 换成 OSM 有数据的真实院校”。
- 换点（ID/owner 不变，仅改场景名/类型/bbox/heat/rating；同步 `tools/scene_names_start.csv`、`work/scene_work_210.csv`、`tools/scenes_meta_bi.csv`、`work/assign_bi.csv`）：
  - 29 十渡（自然景区）→ **莲花池公园**（景区，OSM bbox 39.886–39.895N, 116.303–116.316E）→ PASS（bld 69、edges 2059）
  - 31 云蒙山（自然景区）→ **海淀公园**（景区，39.979–39.989N, 116.284–116.295E）→ PASS（bld 31、edges 2376）
  - 34 潮白河森林公园（自然景区）→ **北京国际雕塑公园**（景区，39.901–39.907N, 116.229–116.247E）→ PASS（bld 69、edges 2662）
  - 66 北京工艺美术职业学院（OSM 无同名）→ **北京外国语大学**（校园，39.951–39.957N, 116.296–116.313E）→ PASS（bld 190、edges 494）
- 重新抓取/重建这 4 张（`--force`，bbox 已人工/自动确定），重算 QA；最终 **70/70 通过/归档**（2 张已有底图归档 + 68 张通过），70 个地图目录，无重复 bbox。
- `check_scenes.py` 新口径在当前 `data/` 7 模板仍 PASS；未改 `data/`；独立 70 张待集成人写 `merge_maps.py` 合并进新 `data/`。
- 王 PR #1 仍未合并（等其按新口径重算）；石仍 2/70。闭的地图工作完成。

## D33 全量合并 PR #1 / PR #2 与进度快照（12/22 晚）

- 用户要求“把现在的进度全部合并起来”。
- 通过 GitHub API 合并：
  - PR #1 `feat/maps-wang` → `main`：merge sha `5e0a5c6`（70 张；王 141–210）。
  - PR #2 `feat/maps-shi` → `main`（原 Draft，先标记 ready）：merge sha `1c19621`（石当前 37 张；071–107 中已交）。
  - 合并后 `main = 1c19621`；两个 PR 均已 closed/merged，0 个 open PR。
- 合并后主线上：**177 / 210 张独立地图**（`maps/bi` 70、`maps/wang` 70、`maps/shi` 37）。
- 集成人对 `wang` / `shi` 统一执行 `tools/recompute_map_qa.py`（新建筑口径）：
  - bi：70/70 通过/归档；
  - wang：69/70（3 归档 + 66 通过），仅 168 石林峡需补（无名建筑也为 0）；
  - shi：30/37（2 归档 + 28 通过），7 张需补，33 张 TODO；
  - 总计：**169 通过/归档、8 需补、33 TODO**。
- 合并后检查发现 **4 组重复 bbox**（177 个目录、173 个不同 bbox），待责任人修/换点：
  - bi 45 北京建筑大学 ↔ wang 200 北京建筑大学(大兴校区)
  - bi 62 北方工业大学(石景山校区) ↔ wang 184 北方工业大学
  - shi 100 灵山 ↔ shi 101 雾灵山
  - shi 107 北京师范大学 ↔ wang 195 北京师范大学(昌平校区)
- 进度表：`work/progress_1222.md`；全局 `work/scene_work_210.csv` 已同步状态。`data/` 仍为 7 模板，未 merge_maps；下一步：补石 33 张 + 8 张需补 + 4 组重复，再 `merge_maps.py` 合成新 data。

## D34 合并王 PR #3（新口径 70/70；12/22 晚）

- 用户确认合并 PR #3（`feat/maps-wang-qa`）；GitHub API 合并成功，`main = 2f2674a`。
- 王侧：70/70 通过（168 石林峡扩 bbox 后通过；195 改昌平育荣校园、184→北京警察学院、200→北京建筑大学(西城校区)，王侧重复 bbox 清零；reach 152/153/183 修到 95–98%）。
- 合并后全量状态：**177/210 已生成；170 通过/归档、7 需补、33 TODO**。bi 70/70、wang 70/70；shi 30/37（30 通过/归档 + 7 需补 + 33 TODO）。
- 重复 bbox 只剩 1 组：**shi 100 灵山 ↔ shi 101 雾灵山**（177 目录、176 不同 bbox）。
- `work/progress_1222.md` 已更新；`work/scene_work_210.csv` 状态已同步。下一步：石补 33 张 + 修 7 需补 + 100/101 重复 → 写 `merge_maps.py` 合进新 `data/` → `check_scenes`/测试/实验/报告。

## D35 合并王 PR #4（校区精度复核；12/22 晚）

- 用户确认“合”；GitHub API 合并 PR #4（`feat/maps-wang-accuracy`），`main = 523b7c9`。
- 修正 3 处“名字对但落到同校另一校区”：179 首都医科大学→燕京医学院（顺义）、191 北京中医药大学→东校区（望京）、201 北京工商大学(阜成路校区)→阜成路；王侧 70/70 通过不变。
- 合并后：177/210；170 通过/归档、7 需补、33 TODO；重复仍只有 shi 100/101。
- 王提醒的潜在跨人重复（石 TODO，建图时核对）：王 181 中国农业大学(东校区) ↔ 石 128 中国农业大学(东校区)；王 201 北京工商大学(阜成路校区) ↔ 石 114 北京工商大学。
- 17 张 reach<95% 为软指标，已记 notes/QA_NOTES；王侧 maps 约 79.9 MB。


## D36 独立地图合并进新 data/，新软件落地（12/23 00:xx）

- 合并石 PR #5（`249505d`）：石 70/70 收尾，210 张独立地图全部通过/归档，无重复 bbox；随后 `main` 拉取到最新。
- 新增 `tools/merge_maps.py`：把 `maps/{bi,wang,shi}/<id>/` 的本地 node/POI id 全局化，合并 `scenes/nodes/edges/poi/areas/footprints`；保留 `users.csv/diaries.csv/media`；旧 `congestion.csv` 占位后由 `tools/build_congestion.py` 重算。
  - 结果：210 场景，1,056,667 节点，2,115,014 有向边，28,578 POI，69,033 面域，7,583 建筑轮廓；合并剔除 41 条孤立 footprint（poiId 不在 poi.csv 中）；CSV 约 126 MB。
  - 新 `data/` 备份旧版到 `数据结构/map_cache/data_before_independent/`；`data_templates/` 保留作对照。
- 验证：
  - `python tools/check_scenes.py` 总体 PASS：场景 210/210、210 PASS/0 FAIL、tags 合法、用户 12、拥堵度 60,480 行、日记 24 条。
  - `test_core` 旧断言 `areas>=50` 在 30 张新图上不成立（旧模板假设；新 QA 实际要求是建筑≥20/设施≥50/边≥200）；已把 `tests/test_core.cpp` 的 data 测试改为按 D30 新口径检查（具名 POI + kind=4 建筑、设施≥50、种类≥10、边≥200）；**1614 pass / 0 fail**。
  - E1–E11 用新 data 重跑（`tools/run_experiments.ps1`），新 CSV 已写入 `docs/experiments/`；报告 6.3 与数据规模/测试数已更新；E*.md 顶部加注：正文旧数，以 CSV/报告为准。
  - `build/data`、`dist/data` 已同步新 data；`dist/travel.exe --shot` 验证：打开 scene 29 显示“莲花池公园”独立地图（截图见 `docs/shot_maps/new_app_029.png`），`--check-load` exit 0。
- 仍待：报告套模板 `report.doc`、5 人可用性测试、最终提交包、真实 AIGC 多模型对比、演示彩排；E*.md 文本未逐篇重写（CSV 已新）。

## D37 行迹小助手 · 一句话规划路线（提高项；12/23）

- 用户提出提高项：内嵌 AI 小助手，一句话帮忙规划路线；选择先做这一项可演示的增量功能。
- 新增 include/service/AiAssistant.h、src/service/AiAssistant.cpp：本地确定性中文意图解析（不是 LLM）。
  - 场景完整名/常用简称，缺省沿用当前场景；交通方式关键词（步行/自行车/电瓶车/混合，支持简单否定和组合）；HH:MM/上午10点/下午3点/10点半 时间 → 15 分钟片。
  - 当前场景 POI 名称最长匹配（同名取评分/热度最高，最多 8 个）；多个 POI 自动走 F8 多点闭环；未点名时按类别词或推荐意图取评分/热度 top-k（默认 3 个景点）。
- 新增 include/ui/AssistantDialog.h、src/ui/AssistantDialog.cpp；主窗口顶部新增「小助手」按钮；对话框先展示解析结果与里程/时间，点「在地图上打开这条路线」才切换场景并调用现有 
outeTime / 	our(kTourAuto)；未改路线/TSP 算法，未改数据契约。
- 新增调试参数 --assistant "<一句话>"（打开对话框并解析）和 --assistant-apply（应用规划，配合 --shot）；截图 docs/shot_assistant.png、shot_assistant_route.png、shot_assistant_tour.png。
- 验证：	est_core 新增 ssistant 组 33 条断言（场景/时间/方式/单点/多点/别名/类别/推荐/混合/空输入）；**1671 项通过 / 0 失败**。README.md、docs/用户手册.md、
eport-draft.md、docs/report/README.md、docs/acceptance/要求对照表.md 中测试数同步为 1671。
- 真实外部 AIGC 多模型对比仍需要 API key；本次不伪造模型响应/用量，不把本地解析写成 LLM 调用。

## D38 report.doc 生成（12/23）

- 用户要求先做 report.doc。仓库无学校官方模板（旧 release-test 的 report.doc 仅 237 字节占位），因此按 docs/report/TEMPLATE.md 的 8 章结构生成自制干净封面 + 页眉页脚 + 可更新目录 + 七张主流程截图。
- 新增 	ools/build_report_doc.py：从 docs/report/report-draft.md 生成 
eport.docx（python-docx；封面、页码字段、TOC 域、三线感表格、代码块、7 图）；新增 	ools/build_report_word.ps1：Word COM 更新字段并将 .docx 另存 Word 97-2003 
eport.doc + 
eport.pdf（必须用 SaveAs2(...,0)，旧 SaveAs 在本机新版 Word 会卡住）。
- 产物：docs/report/report.doc（约 3.0 MB，OLE 文件头 D0CF11E0）、
eport.docx（约 2.86 MB）、
eport.pdf（22 页，Word 导出）；Word 统计 22 页。测试数更新为 1671，含小助手 5.6 节与 7 张截图。
- 已更新 docs/report/report-draft.md 的标题/日期/截图区、docs/report/README.md 状态与重建命令、README 的相关状态。
- 提交前仍需：确认学校官方模板（如有）与三位真实姓名/学号；5 人可用性、真实 AIGC 多模型对比与最终打包另做。


## D39 行迹小助手接入真 DeepSeek AI + 本地回退（12/23）

- 用户提供 DeepSeek key；要求“在线用真 AI，离线/失败用本地规则”。
- 在 PR #6 的 `AssistantDialog` 基础上实现：
  - 配置：`%APPDATA%\TrailWise\ai_config.json`（apiKey/baseUrl/model，不入库；`.gitignore` 忽略 `ai_config.json`，仓库只放 `ai_config.example.json`）；支持 `TRAILWISE_AI_KEY` / `TRAILWISE_AI_BASE_URL` / `TRAILWISE_AI_MODEL`，`TRAILWISE_AI_OFFLINE=1` 强制离线。
  - 在线：本地先解析场景；把场景 + 候选 POI（按热度/评分前 120 + 本地初解目标）+ 原话发给 DeepSeek `/chat/completions`；要求 JSON：mode/depart/targets/recommended/explanation；程序按场景 POI 名称白名单校验、按“一个→1 / 三个或半日游→3”数量约束，然后沿用 `routeTime`/`tour` 计算真实路线；AI 只做理解/选点/解释。
  - 回退：无 key、勾掉在线、20s 超时、网络错误、HTTP 非 2xx、JSON 无可用 POI → 本地 `planRouteFromSentence`；结果显示“解析来源：本地离线（在线 AI 失败：…）”。
  - UI：对话框新增「在线 AI（deepseek-chat；断网/失败自动回退本地）」勾选，默认有 key 勾选；解析来源/ `AI 解读` 显示在结果卡；对话框加高/结果区加高/解释截 200 字。
- 实测（12/23）：
  - DeepSeek API HTTP 200；`推荐好玩的景点，然后帮我规划` → 在线选 3 个点（佛香阁→昆明湖/苏州街等，按 TSP 重排）+ AI 解释，来源显示“在线 AI · deepseek-chat”；
  - `推荐一个好玩的景点，然后帮我规划` → 模型超选 3 个，程序按“一个”约束截为 1 个（佛香阁，1.7km/30min），解释改为单点说明；
  - `TRAILWISE_AI_OFFLINE=1` → 本地规则 3 点，来源“本地离线”，复选框置灰“在线 AI 未配置”；
  - `TRAILWISE_AI_BASE_URL=http://127.0.0.1:9` → 来源“本地离线（在线 AI 失败：网络错误：Connection refused）”，结果与本地一致。
  - 截图：`docs/shot_assistant_online.png`、`shot_assistant_offline.png`、`shot_assistant_fallback.png`、`shot_assistant_one.png`。
  - 构建 `travel`/`test_core` 成功；`test_core` 1671 通过 / 0 失败；`check_scenes` 仍 PASS（数据未改）。
- 安全：key 仅存本机 `%APPDATA%\TrailWise\ai_config.json`，不写入源码/提交；用户曾在聊天中提供 key，建议之后轮换。

- 文档：README/用户手册/report-draft 已加入在线 DeepSeek + 回退说明与 4 张截图；`docs/report/report.docx` 已重新生成（含在线 AI 说明，约 2.87 MB）；`report.doc/pdf` 未能重新生成（Word COM 更新目录时超时/卡住，旧 report.doc 为 11:09 版本，不含在线 AI 段；后续可重跑 `tools\build_report_word.ps1`）。
- 新软件：`build\travel.exe` 已更新并复制到 `dist\travel.exe`；`dist/data` 仍为新独立地图数据。


## D40 离线北京大地图与跨场景导航（12/28）

- 用户与老师确认：除了 210 张场景内独立地图/场景内导航，还需要把 200+ 场景放进一张大地图，支持“从一处导航到另一个场景”；并确认高德 key 只用于构建、运行时必须离线。
- 调研：高德 JS/Web 服务 key 已读；本机 Qt 6.11.1 无 WebEngine/WebChannel；采用 **离线静态底图 + 本地场景级路线图 + Qt 自绘 WorldMapDialog + Dijkstra**，运行时不联网。
- 构建 `tools/build_world.py`（高德仅构建时，key 从环境变量读，不写仓库）：
  - 高德坐标转换配额在 120 个点后报 `CUQPS_HAS_EXCEEDED_THE_LIMIT`，改用本地 WGS84→GCJ-02 公式（约数米误差）；高德仅用于 geocode（43）、路线、静态底图。
  - 43 中央美术学院原 bbox 中心在 553.9km 外，用高德地址查询改为北京望京校区；同时重抓内部图 `maps/bi/043`（bld 290/20、edges 3220、reach 121/125，PASS），重新 `merge_maps --apply` + `build_congestion`，data 统计更新为 1,034,868 节点 / 2,068,007 边 / 28,644 POI / 69,144 面域 / 7,618 轮廓。
  - 远郊阈值 80km（天安门直线）：5 个只展示点：18 司马台、32 松山、101 雾灵山、167 金海湖、168 石林峡；205 个核心场景入路线图。
  - 核心图 kNN(k=4) + 连通分量桥接：513 条边；构建期向高德预取 296 条步行、217 条驾车路线（近的优先步行、远的优先驾车、失败互回退），精简折线；坐标/距离/耗时/折线全部落盘。
  - 底图：高德静态图 zoom=9, 1024×1024@2x → `data/world_bg.png`（约 821KB）；`world_scenes.csv`（210 锚点）/`world_edges.csv`/`world_meta.json`。
- UI `WorldMapDialog` + `WorldCanvas`：主窗口顶部新增「跨场景导航」；显示 210 点（景区/校园/远郊灰点）、下拉可搜索起终点、点标记设终点、交换、滚轮缩放/拖动/重置、路线折线/起终点标签/图例；结果卡显示距离、耗时、方式、途经场景；可进入起点/终点场景回到现有单场景导航。
- 路由显示：Dijkstra 按距离；短路线用高德预取耗时；>8km 的混合步行/驾车耗时按驾车 30km/h 估算并明确标注；场景级图可能经中间场景绕行（如 1→171 龙庆峡 12 节点/143.9km/4h48m 估算），非实时、非逐条道路级导航。
- 验证：`tools/check_world.py` → `WORLD CHECK PASS`（210/205/5、连通、折线/边、5 条路线）；`check_scenes.py` 总体 PASS；`test_core` 1671 PASS；E1–E3 用修正后 data 重跑，报告 6.3 E1–E3 更新。
- 文档/截图：README 新章节、用户手册 5.7、report-draft 5.7/数据规模、验收补充；`docs/shot_world_route.png`（1→171）、`shot_world_short.png`（1→36）、`shot_world_far.png`（远郊提示）、`shot_world_main.png`（主窗口入口）。
- 已知：kNN 图路线可能绕行；未做逐条道路级/实时路况；远郊 5 点只展示；`report.doc/pdf` 未含大地图（Word COM 12/23 卡住旧版）；`report.docx`/report-draft 已更新；key 未入库。
## D41 AI 启发式可用性走查（5 个 AI 画像；12/23）

- 用户要求：5 人真人测试先不管，先做“AI 启发式可用性走查”。在 `docs/ai-heuristic-review` 分支完成。
- 方法：5 个独立 AI 评审会话（同一底层模型 DeepSeek Flash，不同画像）分别作为大一新生、外地游客、带老人小孩游客、摄影打卡游客、效率型重度用户；按 `docs/可用性测试.md` 三条任务卡 + D39 小助手一句话做文档/截图/源码认知走查。**没有启动 GUI、没有网络/API 调用、不是真人测试**。
- 产物：`docs/可用性测试-AI启发式.md`，包含方法/画像/任务卡、逐画像摘要、19 条去重候选问题（高 7 / 中 9 / 低 3）、证据/启发式/严重度/建议、做得好的点、复核方式与局限。
- 主要发现（待实机复核）：`开始导航`只弹 toast、`我的位置`实为固定起点、多点/半日游时间只算路上、在线/离线助手候选顺序与“按评分热度选出”提示冲突、当前场景作用域和默认颐和园不醒目、混合路段裸系数、技术术语（TSP/Huffman/Base64/Qt/env）泄漏；中度的在线请求阻塞/无取消、拖拽顺序被 TSP 重排/清空无撤销等。
- 文档关联：`docs/可用性测试.md` 顶部链接到 AI 走查，明确**不填 5 人真人表、不替代真人测试**；README 的文件树与待办处也加了链接。
- 本文件不是缺陷修复；修复建议按高→中→低排优先级，确认的条目可另开修复分支。


## D42 AI 走查高严重度项修复（12/23）

- 用户要求先修 AI 走查高严重度问题。基于 PR #8 分支 `docs/ai-heuristic-review` 修改 UI 文案/状态，不改路线/TSP/数据契约：
  - H-01 路线卡「开始导航」→「查看高亮路线」，不再声称实时导航；H-02 “我的位置/距当前位置”→默认入口（MapCanvas/MainWindow）；H-03 所有预计时间标“路上约…，不含游览/排队/休息”；H-04 小助手 tour 摘要不再用箭头、候选列表用顿号，最终顺序只保留“闭环顺序”，在线模式去掉“按评分与热度选出”的本地提示；H-05 搜索 placeholder/无结果/推荐标题/空推荐显示当前场景并提示换场景；H-06 启动先 show() 并显示“正在加载 210 个场景，请稍候…”遮盖层；H-07 混合路线逐段改成“步行 1.2 公里 · 约 30 分钟（较拥挤）”、换乘按分钟；M-05 详情卡改用当前出发片 routeTime，和路线卡对齐（佛香阁 10:00 43 分钟）。
- 验证：`cmake --build build --target travel test_core -j 8` 成功；`build\\test_core.exe` **1671 pass / 0 fail**；`--assistant`/`--assistant-apply` 截图验证修改后文案（`build/uxfix_route.png`、`uxfix_tour.png`、`uxfix_assistant_tour.png`）。
- 另修 M-07：日记评分由“★ 4.9（52 人）”改“★ 4.9（52 次评分）”，不把累计提交次数当人数。
- 文档：`docs/可用性测试-AI启发式.md` 第 8 节添加修复记录；README/用户手册更新“查看高亮路线”等文案。其余 M/L 项保留待办。


## D43 AI 走查余下 M/L 项全部修复（12/23）

- 用户要求“全修啊，别有遗漏”。在 PR #8 分支继续修余下 19 条候选问题的中/低项；不改核心算法/数据契约。
- 交互与状态：M-01 小助手在线请求可切“取消请求”、防重复提交、错误中文化；AIGC 外部字幕改由 QThread 后台获取，窗口先播本地分镜，返回后替换字幕/来源。M-04 多点重新排序有提示、改参数/目标显示“请重新规划”、清空/退出有确认。M-06 在线开关移到输入前，新增“换本地规则候选/换在线 AI 候选”，解析来源置顶。L-02 增加就地能力边界和“我理解为…”结果；L-03 算法下拉默认折叠为“高级算法 ▾”。
- 文案与可读性：M-02 把 TSP/算法名折叠、把 Huffman/Base64/Qt/环境变量等改为“本机存档/校验存档/预览旅游动画/本机动画”等用户词；M-03 推荐条目加命中兴趣与排序说明；M-07 评分“次评分”；M-08 新增 AIGC“保存当前画面”PNG 与预览文案；M-09 搜索结果加默认入口距离/步行时间。
- 截图：用当前构建重拍 17 张关键 docs 截图（主界面/搜索/推荐/周边/路线/多点/日记/AIGC/本地助手等）；依赖真实 DeepSeek 的 online/one 旧截图未重拍（当前环境无 key），fallback 截图已用无网络假端点重拍；docs 已注明。build 下新增验证截图 `uxfix_route.png`、`uxfix_tour2.png`、`uxfix_assistant2.png`、`uxfix_aigc.png`。
- 验证：`cmake --build build --target travel test_core -j 8` 成功；`test_core` **1671 pass / 0 fail**；离线 `--assistant`/`--assistant-apply`、日记/AIGC 截图通过。`docs/可用性测试-AI启发式.md` 第 8 节改为“全部 19 项已处理”清单。
- 额外：D39 在 `AssistantDialog.cpp` 为候选 POI 排序引入的 `std::sort` 已改为手写插入排序，恢复生产 `src/` 无 `std::sort`。


## D44 一张大地图 + 课程算法补缺（12/28）

- 老师意见：210 张图要放到一张大地图；内部场景已做，先补入口连通，其他景点可只做背景/入口。
- 实现：加载 210 个普通场景后，`AppService::buildWorldScene()` 从 `data/world_origins.csv` 取入口经纬度、统一投影，派生第 211 个 **大地图** 场景（type=大地图）。210 个入口节点 + 210 个 POI；用自写 `include/algo/Kruskal.h`（并查集 + 自写小顶堆）生成 209 条入口连通边（418 有向边）。连线是入口 MST 示意，不是实测跨城道路；进入景点后仍用原内部真实地图。
- UI：`MainWindow::loadData()` 默认先开大地图；详情卡在世界图显示「进入景点」，点开对应内部场景；世界图显示 210 个入口标签，默认视野取 0.5%–99.5% 分位，远端 1 个 490 km 场景可在缩小时看到。`MapCanvas::facilityVisible` 让大地图入口默认可见。
- 课程算法：新增自写 `include/algo/AStar.h`（静态距离路线，h=0.85×欧氏距离；实测本地个别边长/direct 0.894，乘 0.85 可采纳），`AppService::route(byTime=false)` 使用；时间/混合路线仍 Dijkstra。补 `testAStar`（合成图 + 12 对真实目的点与 Dijkstra 对拍 0 差异）、`testKruskal`、世界图 210 节点/418 边/POI 可达断言。
- 验证：`cmake --build build --target travel test_core -j 8` 成功；`test_core` **1664 pass / 0 fail**。`build/world_test4.png` 可见大地图 210 入口和 MST 连线。
- 文档：`docs/big-map.md`（当前实现/边界/下一步）、`docs/course-algorithm-audit.md`（课程知识点→真实落点/缺口）；README 加链接；`tools/build_world_origins.py` + `data/world_origins.csv`。未伪造课件算法；未声称 AVL/B+树/外部排序等未实现内容。


## D45 课程算法二次复核（12/28）

- 复核目标：老师要求核心算法自己写；检查生产核心是否还在借标准库算法。
- 发现并修复：`Tsp.h` 仍用 `std::next_permutation` / `std::reverse`（全排列枚举、2-opt 反转）→ 改为 `tsp_detail::nextPermutation` / `rangeReverse` 手写；`SceneIndex::contains` 的 `std::string::find` → 新增 `include/algo/Kmp.h` 自写 KMP 并用于候选复核。核心 `include/algo|core, src/core|index|service` 复查 `std::sort / next_permutation / reverse / lower_bound / find_if` 等算法调用为 0。
- 测试新增：`testKmp`（含中文/重叠/边界）、世界图 POI 顺序与内部场景一一对应断言；当前 `test_core` **1671 pass / 0 fail**（`build/test_audit2.log`）。
- 交付：`tools/merge_maps.py` 现在也输出/应用 `world_origins.csv`，保证重跑数据合并后大地图入口数据不丢；`docs/shot_world.png` 补入报告图。
- 报告：`docs/report/report-draft.md` 已加入大地图、A*/KMP/Kruskal 与“手写边界”说明，测试数更新为 1671；重新生成 `report.docx`、`report.pdf`（23 页）和 `report.doc`；`docs/shot_world.png` 已补。
- 说明：老师给的课件里没有看到 A* 的明确文字，但老师口头点名；A* 已按真实静态距离路由接入并通过对拍。没有伪造 AVL/B+树/外部排序/拓扑排序等未实现内容。


## D46 合并最新 main（PR #8/#9）与离线跨场景导航层整合（12/28）

- 合并时远端 main 已含王/石侧 D41–D45：默认派生「大地图 · 全国景点连通」入口层（210 入口 / Kruskal MST 418 有向边 / 点入口进入景点）、A*/Kruskal/KMP 自写、AI 走查 19 项 UX 修复；`test_core` 1671。
- 解决 3 处冲突：decision-log 保留双方 D40/D41–D45；用户手册合并 28,644 POI + 默认大地图说明；report.docx 选本地后重新生成。自动合并保留两套大地图：默认入口层 + 顶部「跨场景导航」离线高德底图/路线层（按钮改名避免混淆）。
- 43 修正后入口变化：重生成 `data/world_origins.csv`（210 个入口，43 已回北京；远端 490km 异常点消失）；>80km 远郊 5 个（18/32/101/167/168）只展示。
- 合并后验证：build travel/test_core 成功；`test_core` **1671 pass / 0 fail**；`check_scenes` 总体 PASS；`check_world.py` → **WORLD CHECK PASS**。
- 文档：README 增「跨场景导航」入口/边界；report-draft 5.7/D44 互补说明；用户手册 5.7；`docs/big-map.md` 增 D46 补充；acceptance 补充；`report.docx` 重新生成；`report.doc/pdf` 仍为远端 D45 版本（无离线跨场景导航说明）；后续可重跑 Word。


## D47 Apple 风格界面改造（12/28，按桌面「苹果风格改造.txt」）

- 用户提供 `C:\Users\Administrator\Desktop\苹果风格改造.txt` 并要求大改造。采用暖白/暖灰/白卡片、低饱和蓝绿橙、18px 卡片、16px 搜索、轻阴影、细边框；不引入 Qlementine（外网拉库/构建风险），沿用 Qt Widgets 自绘 + `Theme.h` 统一 token。
- 改动：`include/ui/Theme.h` 新调色板（accent #3478F6、sage #68A68D、orange #F2A65A、sidebar #F3F3F1、ink #242424、line #E8E8E6）；`src/ui/*.cpp` 全局旧色替换；`Widgets.cpp` 卡片/搜索/logo/阴影重绘；`MapCanvas.cpp` 水/绿地/路网暖调；`main.cpp` Fusion + 暖白 Palette；`MainWindow` 新增左侧「探索北京」栏（8 推荐目的地 + 全部 210 + 小助手入口），品牌改「行迹 TrailWise」双行。
- 截图：`docs/shot_apple_main.png`（默认入口大地图+侧栏）、`shot_apple_scene.png`（颐和园内部）、`shot_apple_world.png`（跨场景导航）、`shot_apple_assistant.png`（离线小助手）；保留旧截图。
- 验证：`build/travel.exe` 编译成功；`test_core` **1671 pass / 0 fail**；`check_scenes` PASS、`check_world` PASS（数据/算法未改）。未做重型毛玻璃/完整动效；小助手在线 DeepSeek 与侧栏/大地图功能不变。


## D48 移除左侧「探索北京」侧栏（12/28）

- 用户反馈侧栏挡地图、碍事；移除 `MainWindow` 的 `exploreCard_` 创建与布局偏移，地图恢复全宽；顶部大类/排序/推荐/多点/日记/小助手/跨场景导航与场景切换入口保留。
- 苹果风配色、圆角卡片、暖白 Fusion、低饱和地图与对话框主题保留；重拍 `docs/shot_apple_main.png` / `shot_apple_scene.png`，`docs/shot_world_main.png` 同步为无侧栏版。
- 验证：`build/travel.exe` 编译成功；`test_core` 1671 pass / 0 fail。


## D49 默认大地图改版：真实路网层替代入口 MST（12/28 晚）

- 用户反馈默认「大地图」像“人骨头”：210 个入口只连 MST 直线，没有路。改为默认启动打开离线 `WorldMapDialog`（高德静态底图 + 513 段预取道路折线全部以淡蓝画在底图上 + 210 场景点；本次路线粗蓝高亮）。
- `MainWindow::loadData` 默认改为 0 号真实场景（关闭大地图后的背景）；`fillSceneMenu` 跳过旧的 type=="大地图" 派生场景；旧入口 MST 层保留在 `AppService`/`test_core`，不默认显示、不进场景菜单。
- `main.cpp`：普通无参数启动自动 `openWorldMapForDemo(1,36)`；新增 `--auto-world` 供截图/验证；`--world` 仍手动打开。
- 截图：`docs/shot_world_roads.png`（默认启动：底图+路网+路线）、`docs/shot_apple_main.png`（关闭大地图后的默认颐和园）；验证：build 成功、`--auto-world --shot` 截图、`test_core` 1671 pass / 0 fail、`check_world` PASS。
