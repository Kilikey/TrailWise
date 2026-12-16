param(
    [string]$Only = ""
)

# E1–E11 一键复现：编译 bench_core 并写出 docs/experiments/E1..E11.csv
# 用法：run_experiments.ps1 [E1|E2|...|E11]（不传则全部）
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$qtRoot = $null
foreach ($cand in @("D:\Qt", "D:\Qtc")) {
    if (Test-Path (Join-Path $cand "6.11.1\mingw_64\bin\qmake.exe")) { $qtRoot = $cand; break }
}
if (-not $qtRoot) { throw "找不到 Qt 6.11.1（尝试过 D:\Qt 与 D:\Qtc）" }
$env:PATH = "$qtRoot\Tools\mingw1310_64\bin;$qtRoot\Tools\Ninja;$qtRoot\Tools\CMake_64\bin;$qtRoot\6.11.1\mingw_64\bin;" + $env:PATH

if (-not (Test-Path "build\CMakeCache.txt")) {
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
          -DCMAKE_PREFIX_PATH="$qtRoot\6.11.1\mingw_64" `
          -DCMAKE_CXX_COMPILER="$qtRoot\Tools\mingw1310_64\bin\g++.exe"
}
cmake --build build --target bench_core -j 8
if ($LASTEXITCODE -ne 0) { throw "bench_core 编译失败" }

$benchArgs = @("data", "docs\experiments")
if ($Only -ne "") { $benchArgs += $Only }
& ".\build\bench_core.exe" @benchArgs
if ($LASTEXITCODE -ne 0) { throw "bench_core 运行失败" }
