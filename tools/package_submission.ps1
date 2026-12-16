# 教学目标提交包：姓名1-姓名2-姓名3/{report.doc, run.exe, source_code, document}
# 用法示例（项目根目录执行）：
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\package_submission.ps1 `
#       -TeamFolder "闭君耀-石XX-王XX" -ReportPath "D:\path\report.doc"
# 只做打包测试（报告还没写）：
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\package_submission.ps1 `
#       -TeamFolder "TrailWise-打包测试" -OutDir "D:\dev\release-test" -AllowMissingReport -SmokeTest

param(
    [string]$ProjectDir = "D:\dev\travel",
    [string]$OutDir = "D:\dev\release",
    [string]$TeamFolder = "姓名1-姓名2-姓名3",
    [string]$ReportPath = "",
    [switch]$AllowMissingReport,
    [switch]$SkipBuild,
    [switch]$Zip,
    [switch]$Force,
    [switch]$SmokeTest
)

$ErrorActionPreference = "Stop"

function Find-QtRoot {
    foreach ($cand in @("D:\Qt", "D:\Qtc")) {
        if (Test-Path -LiteralPath (Join-Path $cand "6.11.1\mingw_64\bin\qmake.exe")) { return $cand }
    }
    return $null
}

$qtRoot = Find-QtRoot
if (-not $qtRoot) { throw "找不到 Qt 6.11.1（尝试过 D:\Qt 与 D:\Qtc）" }
$mingwBin = Join-Path $qtRoot "Tools\mingw1310_64\bin"
$ninjaBin = Join-Path $qtRoot "Tools\Ninja"
$cmakeBin = Join-Path $qtRoot "Tools\CMake_64\bin"
$qtBin = Join-Path $qtRoot "6.11.1\mingw_64\bin"
$windeployqt = Join-Path $qtBin "windeployqt.exe"
if (-not (Test-Path -LiteralPath $windeployqt)) { throw "找不到 $windeployqt" }
$env:PATH = "$mingwBin;$ninjaBin;$cmakeBin;$qtBin;" + $env:PATH

$buildDir = Join-Path $ProjectDir "build"
if (-not $SkipBuild) {
    if (-not (Test-Path -LiteralPath (Join-Path $buildDir "CMakeCache.txt"))) {
        & cmake -S $ProjectDir -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=Release `
            "-DCMAKE_PREFIX_PATH=$qtRoot/6.11.1/mingw_64" `
            "-DCMAKE_CXX_COMPILER=$qtRoot/Tools/mingw1310_64/bin/g++.exe"
        if ($LASTEXITCODE -ne 0) { throw "CMake 配置失败" }
    }
    & cmake --build $buildDir --target travel -j 8
    if ($LASTEXITCODE -ne 0) { throw "travel 构建失败" }
}
$travelExe = Join-Path $buildDir "travel.exe"
if (-not (Test-Path -LiteralPath $travelExe)) { throw "找不到 $travelExe" }

# 报告：优先 -ReportPath，其次项目根目录 report.doc / docs/report/report.doc
$report = $null
if ($ReportPath -ne "") {
    if (Test-Path -LiteralPath $ReportPath) {
        $report = (Resolve-Path -LiteralPath $ReportPath).Path
    } else {
        throw "指定的报告不存在：$ReportPath"
    }
} else {
    foreach ($cand in @((Join-Path $ProjectDir "report.doc"), (Join-Path $ProjectDir "docs\report\report.doc"))) {
        if (Test-Path -LiteralPath $cand) { $report = $cand; break }
    }
}
if (-not $report -and -not $AllowMissingReport) {
    throw "未找到 report.doc。请用 -ReportPath 指定报告；如果只是做打包测试，可加 -AllowMissingReport"
}

$manual = $null
foreach ($rel in @(
    "docs\用户手册.md", "docs\用户手册.docx", "docs\用户手册.doc", "docs\用户手册.pdf",
    "docs\用户使用说明.md", "docs\用户使用说明.docx", "docs\用户使用说明.doc", "docs\用户使用说明.pdf"
)) {
    $p = Join-Path $ProjectDir $rel
    if (Test-Path -LiteralPath $p) { $manual = $p; break }
}

if (-not (Test-Path -LiteralPath $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
$final = Join-Path $OutDir $TeamFolder
if (Test-Path -LiteralPath $final) {
    if ($Force) {
        Remove-Item -LiteralPath $final -Recurse -Force
    } else {
        throw "目标目录已存在（加 -Force 才覆盖）：$final"
    }
}
# 先在 ASCII 临时目录完成 windeployqt，避免中文路径部署坑；最后再改名为正式文件夹
$pkg = Join-Path $OutDir ("_trailwise_stage_" + $PID)
if (Test-Path -LiteralPath $pkg) { Remove-Item -LiteralPath $pkg -Recurse -Force }
New-Item -ItemType Directory -Path $pkg -Force | Out-Null
Write-Host "[1/6] 生成 run.exe ..."
$runExe = Join-Path $pkg "run.exe"
Copy-Item -LiteralPath $travelExe -Destination $runExe
& $windeployqt --release --no-translations --no-opengl-sw $runExe
if ($LASTEXITCODE -ne 0) { throw "windeployqt 失败" }

Write-Host "[2/6] 复制 data/ ..."
Copy-Item -LiteralPath (Join-Path $ProjectDir "data") -Destination (Join-Path $pkg "data") -Recurse
foreach ($p in @("data\aigc_log.csv")) {
    $full = Join-Path $pkg $p
    if (Test-Path -LiteralPath $full) { Remove-Item -LiteralPath $full -Force }
}

Write-Host "[3/6] 写入 report.doc ..."
if ($report) {
    Copy-Item -LiteralPath $report -Destination (Join-Path $pkg "report.doc")
} else {
    $placeholder = @'
【占位文件】正式提交前必须替换为学校课程设计报告表（封面）+ 8 章正文。

本文件由 tools/package_submission.ps1 在 -AllowMissingReport 模式下生成，仅用于打包测试，不能直接提交。
'@
    [System.IO.File]::WriteAllText((Join-Path $pkg "report.doc"), $placeholder,
        (New-Object System.Text.UTF8Encoding($true)))
}

Write-Host "[4/6] 复制 source_code/ ..."
$srcDir = Join-Path $pkg "source_code"
New-Item -ItemType Directory -Path $srcDir | Out-Null
foreach ($f in @("README.md", "CMakeLists.txt", ".gitignore")) {
    $p = Join-Path $ProjectDir $f
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $srcDir }
}
foreach ($d in @("include", "src", "tests", "tools", "data")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir $d) -Destination (Join-Path $srcDir $d) -Recurse
}
foreach ($p in @("tools\_cache", "tools\__pycache__", "data\aigc_log.csv")) {
    $full = Join-Path $srcDir $p
    if (Test-Path -LiteralPath $full) { Remove-Item -LiteralPath $full -Recurse -Force }
}
$srcDocs = Join-Path $srcDir "docs"
New-Item -ItemType Directory -Path $srcDocs -Force | Out-Null
if (Test-Path -LiteralPath (Join-Path $ProjectDir "docs\experiments")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\experiments") -Destination (Join-Path $srcDocs "experiments") -Recurse
}

Write-Host "[5/6] 复制 document/ ..."
$docDir = Join-Path $pkg "document"
New-Item -ItemType Directory -Path $docDir | Out-Null
$designDir = Join-Path $docDir "设计文档"
$testDir = Join-Path $docDir "测试与实验"
$shotDir = Join-Path $docDir "截图"
foreach ($d in @($designDir, $testDir, $shotDir)) { New-Item -ItemType Directory -Path $d -Force | Out-Null }
Copy-Item -LiteralPath (Join-Path $ProjectDir "README.md") -Destination (Join-Path $docDir "项目说明.md")
foreach ($f in @("TEAM.md", "decision-log.md", "三方AI约束守则.md", "测试账号.md",
                 "计划书v2-200场景与三人分工.docx", "计划书v2-200场景与三人分工（预览）.pdf")) {
    $p = Join-Path $ProjectDir "docs\$f"
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $designDir }
}
foreach ($d in @("experiments", "llm-log")) {
    $p = Join-Path $ProjectDir "docs\$d"
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination (Join-Path $testDir $d) -Recurse }
}
if (Test-Path -LiteralPath (Join-Path $ProjectDir "docs\report")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\report") -Destination (Join-Path $docDir "报告") -Recurse
}
foreach ($f in @("小论文.md", "可用性测试.md", "三方AI约束守则-微信版.md")) {
    $p = Join-Path $ProjectDir "docs\$f"
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $docDir }
}
if (Test-Path -LiteralPath (Join-Path $ProjectDir "docs\weekly")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\weekly") -Destination (Join-Path $docDir "周报") -Recurse
}
if (Test-Path -LiteralPath (Join-Path $ProjectDir "docs\acceptance")) {
    Copy-Item -LiteralPath (Join-Path $ProjectDir "docs\acceptance") -Destination (Join-Path $docDir "验收") -Recurse
}
$shots = Get-ChildItem -Path (Join-Path $ProjectDir "docs") -Filter "shot_*.png" -ErrorAction SilentlyContinue
if ($shots) { $shots | Copy-Item -Destination $shotDir }
if ($manual) {
    $ext = [System.IO.Path]::GetExtension($manual)
    Copy-Item -LiteralPath $manual -Destination (Join-Path $docDir ("用户手册" + $ext))
} else {
    Write-Warning "没有找到用户手册（docs\用户手册.* / docs\用户使用说明.*）；正式提交前请补上。"
}

$commit = ""
$branch = ""
$dirty = ""
try {
    $commit = (& git -C $ProjectDir rev-parse --short HEAD 2>$null | Select-Object -First 1)
    $branch = (& git -C $ProjectDir rev-parse --abbrev-ref HEAD 2>$null | Select-Object -First 1)
    $dirty = (& git -C $ProjectDir status --porcelain 2>$null | Out-String).Trim()
} catch { }
$now = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
$manifest = @"
# 提交包文档清单

- 生成时间：$now
- 项目版本：$branch @ $commit
- 生成脚本：tools/package_submission.ps1

## 根目录
- report.doc：$(if ($report) { "已包含" } else { "占位文件（尚未写正式报告）" })
- run.exe：当前 Release 的 travel.exe，已用 windeployqt 部署 Qt 运行库；data/ 在 run.exe 同目录
- source_code/：README、CMakeLists、include/src/tests/tools/data（不含 build、.git、缓存）
- document/：本文件夹

## document 内容
- 项目说明.md：项目 README
- 设计文档/：TEAM、决策记录、三方 AI 守则、测试账号、计划书
- 测试与实验/：E1–E11 实验报告与 CSV、llm-log
- 截图/：docs/shot_*.png
- 验收/：验收走查与要求对照（如果已生成）
- 报告/：报告底稿 report-draft.md、提交说明、模板
- 小论文.md：小论文草稿
- 周报/：docs/weekly
- 可用性测试.md：5 人可用性测试任务卡
- 用户手册：$(if ($manual) { "已包含 " + [System.IO.Path]::GetFileName($manual) } else { "待补" })
"@
[System.IO.File]::WriteAllText((Join-Path $docDir "00-文档清单.md"), $manifest,
    (New-Object System.Text.UTF8Encoding($true)))

$info = @"
生成时间：$now
Git 分支：$branch
Git 提交：$commit
工作区未提交改动：
$dirty

Qt：$qtRoot
构建类型：Release
"@
[System.IO.File]::WriteAllText((Join-Path $docDir "版本与打包信息.txt"), $info,
    (New-Object System.Text.UTF8Encoding($true)))

Write-Host "[6/6] 校验 ..."
foreach ($f in @("report.doc", "run.exe", "data\scenes.csv")) {
    if (-not (Test-Path -LiteralPath (Join-Path $pkg $f))) { throw "缺少 $f" }
}
if (-not (Test-Path -LiteralPath (Join-Path $pkg "source_code\CMakeLists.txt"))) { throw "source_code 不完整" }
if (-not (Test-Path -LiteralPath (Join-Path $pkg "document\00-文档清单.md"))) { throw "document 不完整" }

if (Test-Path -LiteralPath $final) { Remove-Item -LiteralPath $final -Recurse -Force }
Move-Item -LiteralPath $pkg -Destination $final
$pkg = $final
$runExe = Join-Path $pkg "run.exe"
$zipPath = Join-Path $OutDir ($TeamFolder + ".zip")
if ($Zip) {
    if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
    Compress-Archive -Path $pkg -DestinationPath $zipPath -CompressionLevel Optimal
    Write-Host "zip: $zipPath"
}

if ($SmokeTest) {
    Write-Host "冒烟测试 1/2：在最小 PATH 下运行 run.exe --check-load ..."
    $oldPath = $env:PATH
    try {
        $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
        $p = Start-Process -FilePath $runExe -ArgumentList @("--check-load") -PassThru
        if (-not $p.WaitForExit(90000)) {
            try { $p.Kill() } catch { }
            throw "run.exe --check-load 超时"
        }
        $p.Refresh()
        if ($p.ExitCode -ne 0) {
            throw "run.exe --check-load 返回 $($p.ExitCode)，数据装载失败（常见原因：中文路径读写）"
        }
    } finally {
        $env:PATH = $oldPath
    }
    Write-Host "冒烟测试 2/2：在最小 PATH 下启动 run.exe --shot ..."
    $smoke = Join-Path $env:TEMP "trailwise_submission_smoke.png"
    if (Test-Path -LiteralPath $smoke) { Remove-Item -LiteralPath $smoke -Force }
    try {
        $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
        $p = Start-Process -FilePath $runExe -ArgumentList @("--shot", $smoke) -PassThru
        if (-not $p.WaitForExit(90000)) {
            try { $p.Kill() } catch { }
            throw "run.exe 冒烟测试超时"
        }
    } finally {
        $env:PATH = $oldPath
    }
    if (-not (Test-Path -LiteralPath $smoke)) { throw "run.exe 冒烟测试没有生成截图" }
    Write-Host "冒烟测试通过：$smoke"
}

if ($TeamFolder -like "姓名1*") {
    Write-Warning "TeamFolder 仍是占位名；正式提交请改成 姓名1-姓名2-姓名3。"
}
if (-not $report) {
    Write-Warning "report.doc 是占位文件；正式提交前必须替换为学校课程设计报告表 + 8 章正文。"
}
Write-Host "已生成：$pkg"
Write-Host "结构：report.doc / run.exe / source_code / document"
