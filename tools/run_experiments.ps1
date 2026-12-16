param(
    [string]$Only = ""
)

# E4–E7 一键复现：编译 bench_core 并写出 docs/experiments/E4..E7.csv
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$env:PATH = "D:\Qtc\Tools\mingw1310_64\bin;D:\Qtc\Tools\Ninja;D:\Qtc\Tools\CMake_64\bin;D:\Qtc\6.11.1\mingw_64\bin;" + $env:PATH

if (-not (Test-Path "build\CMakeCache.txt")) {
    cmake -S . -B build -G Ninja
}
cmake --build build --target bench_core -j 8
if ($LASTEXITCODE -ne 0) { throw "bench_core 编译失败" }

$benchArgs = @("data", "docs\experiments")
if ($Only -ne "") { $benchArgs += $Only }
& ".\build\bench_core.exe" @benchArgs
if ($LASTEXITCODE -ne 0) { throw "bench_core 运行失败" }
