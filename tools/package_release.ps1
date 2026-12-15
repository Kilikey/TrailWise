# 打包分发包：应用（dist）+ 交接文档 + 源代码 -> 一个 zip
# 用法（在项目根目录执行）：
#   pwsh -ExecutionPolicy Bypass -File tools\package_release.ps1
param(
    [string]$ProjectDir = "D:\dev\travel",
    [string]$OutDir = "D:\Backup\Documents\File\Homework\数据结构"
)

$ErrorActionPreference = "Stop"

$stamp = Get-Date -Format "yyyyMMdd"
$pkgName = "行迹-个性化旅游系统-v0.3-$stamp"
$stage = Join-Path $env:TEMP $pkgName
$zip = Join-Path $OutDir "$pkgName.zip"

if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage | Out-Null

# ---- 应用（可直接运行的 exe + Qt 运行库 + 插件 + data） ----
Copy-Item -LiteralPath (Join-Path $ProjectDir "dist") -Destination (Join-Path $stage "应用") -Recurse

# ---- 交接文档 ----
$docs = Join-Path $stage "交接文档"
New-Item -ItemType Directory -Path $docs | Out-Null
Copy-Item -LiteralPath (Join-Path $ProjectDir "README.md") -Destination (Join-Path $docs "README.md")
foreach ($f in @("TEAM.md", "decision-log.md", "计划书v2-200场景与三人分工.docx", "计划书v2-200场景与三人分工（预览）.pdf")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\$f") -Destination $docs
}
New-Item -ItemType Directory -Path (Join-Path $docs "截图") | Out-Null
Copy-Item -Path (Join-Path $ProjectDir "docs\shot_*.png") -Destination (Join-Path $docs "截图")
foreach ($d in @("weekly", "experiments", "llm-log", "report")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\$d") -Destination (Join-Path $docs $d) -Recurse
}
New-Item -ItemType Directory -Path (Join-Path $docs "github模板\ISSUE_TEMPLATE") -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $ProjectDir ".github\pull_request_template.md") -Destination (Join-Path $docs "github模板")
Copy-Item -Path (Join-Path $ProjectDir ".github\ISSUE_TEMPLATE\*") -Destination (Join-Path $docs "github模板\ISSUE_TEMPLATE")

# ---- 源代码（不含 .git / build / dist / docs / 缓存） ----
$src = Join-Path $stage "源代码"
New-Item -ItemType Directory -Path $src | Out-Null
foreach ($f in @("README.md", "CMakeLists.txt", ".gitignore")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir $f) -Destination $src
}
foreach ($d in @("include", "src", "tests", "tools", "data")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir $d) -Destination (Join-Path $src $d) -Recurse
}
foreach ($p in @("tools\_cache", "tools\__pycache__")) {
    Remove-Item -LiteralPath (Join-Path $src $p) -Recurse -Force -ErrorAction SilentlyContinue
}

# ---- 00-先读我.txt ----
$head = @'
行迹 · 个性化旅游系统 — 分发包 v0.3
导出日期：2026-12-15
数据版权：© OpenStreetMap contributors，ODbL 1.0

一、包里有什么
  应用\        可直接运行的 Windows 程序（Qt 6.11 运行库与插件已打包）
  交接文档\    使用说明、执行计划书、团队分工、决策记录、截图、各类模板
  源代码\      完整工程（C++17 + Qt Widgets + CMake），可继续开发

二、怎么运行
  1) 把整个压缩包解压到任意英文路径（建议 D:\travel）；不要只拷 travel.exe。
  2) 双击 应用\travel.exe；出现地图窗口即成功。
  3) 需要 64 位 Windows 10/11。首次启动读取 应用\data\ 下的 CSV（当前 2 个真实场景）。

三、先看什么
  - 交接文档\计划书v2-200场景与三人分工.docx   23 页执行计划（200 场景冲刺 + 三人分工 + 里程碑）
  - 交接文档\README.md                          工程说明、构建方式、数据格式
  - 交接文档\TEAM.md                            协作速查（分支/分工/合并规则）
  - 交接文档\decision-log.md                    技术决策与踩坑记录
  - 交接文档\截图\                              界面截图

四、当前完成度（v0.3）
  已具备：真实 OSM 地图（北邮西土城校区、颐和园；建筑轮廓/水面/绿地/路网/POI）；
          名称/类别/关键字搜索（哈希 + 前缀 Trie + bigram 倒排 + 类别位图，不扫全表）；
          单目标最短路径（步行/自行车/电瓶车）；周边设施（图距离 top-K）；图层/场景切换；
          自研容器/堆/位图/图；test_core 62 项断言全过。
  未完成：210 个场景（当前 2 个）、时变拥挤度、多交通工具混合、多点 TSP、
          日记（撰写/浏览/评分/排序/精确查找/全文检索/压缩/推荐）、登录/多用户、AIGC、
          11 组对比实验、最终报告；颐和园服务设施 32/50 待补。
  详见 交接文档\计划书v2 第 2、5 章。

五、继续开发
  环境：Qt 6.11.1 (mingw_64) + MinGW-w64 GCC 13.1 + CMake 3.30 + Ninja；
        源码请放到纯英文路径（如 D:\dev\travel），moc 不支持中文输出路径。
  构建：见 交接文档\README.md 的“构建”一节（命令行 4 行）。
  测试：build\test_core.exe；数据体检：python tools\check_scenes.py。
  协作：交接文档\TEAM.md + 计划书v2 第 7 章。

六、已知问题
  - 热度/评分/拥挤度为演示数据，非真实 OSM 属性；
  - 个别园区在 OSM 中步道与园外道路不连通，fetch_osm 已做“吸附到主分量”，路线可能略绕；
  - 地图为自绘风格，不是高德/腾讯级别的完整底图；
  - 当前只有 2 个真实场景。
'@
[System.IO.File]::WriteAllText((Join-Path $stage "00-先读我.txt"), $head, (New-Object System.Text.UTF8Encoding($true)))

# ---- zip ----
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
if (-not (Test-Path -LiteralPath $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
Write-Host "created: $zip"
Write-Host ("size: {0:N1} MB" -f ((Get-Item -LiteralPath $zip).Length / 1MB))
