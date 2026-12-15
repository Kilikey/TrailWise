# 把当前分支推送到 GitHub（本机网络兜底：直连 → 本地代理 → DoH + 临时 hosts，结束后恢复 hosts）
# 用法：powershell -NoProfile -ExecutionPolicy Bypass -File tools\push_github.ps1
param(
    [string]$ProjectDir = "D:\dev\travel",
    [string]$Remote = "https://github.com/Kilikey/TrailWise.git",
    [string]$Branch = "main"
)

$ErrorActionPreference = "Continue"   # git 的正常进度会写到 stderr，不能当异常
$env:GIT_TERMINAL_PROMPT = "0"

function Push-Git {
    & git -C $ProjectDir -c http.proxy= -c https.proxy= push $Remote $Branch 2>&1 |
        ForEach-Object { Write-Host $_ }
    return $LASTEXITCODE
}

function Push-Proxy([string]$proxy) {
    & git -C $ProjectDir -c "http.proxy=$proxy" -c "https.proxy=$proxy" push $Remote $Branch 2>&1 |
        ForEach-Object { Write-Host $_ }
    return $LASTEXITCODE
}

Write-Host "[1/4] 直接推送（清空代理）..."
$code = Push-Git
if ($code -eq 0) {
    Write-Host "push OK"
    exit 0
}

Write-Host "[2/4] 尝试本机常见代理端口（7897 / 7890 / 10809 / 1080）..."
foreach ($proxy in @("http://127.0.0.1:7897", "http://127.0.0.1:7890", "http://127.0.0.1:10809", "http://127.0.0.1:1080")) {
    $probe = & curl.exe -sS -o NUL -w "%{http_code}" --ssl-no-revoke -x $proxy --max-time 6 https://github.com/ 2>$null
    if ("$probe" -match '^[23]') {
        Write-Host "  代理可用：$proxy"
        $code = Push-Proxy $proxy
        if ($code -eq 0) {
            Write-Host "push OK"
            exit 0
        }
        Write-Host "  经代理推送失败，继续尝试..."
    }
}

Write-Host "[3/4] 尝试 DoH 解析可用 IP ..."
$ips = @()
try {
    $resp = Invoke-RestMethod -Uri "https://cloudflare-dns.com/dns-query?name=github.com&type=A" `
        -Headers @{ accept = "application/dns-json" } -TimeoutSec 15
    $ips = @($resp.Answer | Where-Object { $_.type -eq 1 } | ForEach-Object { $_.data })
} catch { }
if ($ips.Count -eq 0) {
    Write-Host "DoH 解析失败，无法自动兜底；请启动 Clash 后重试"
    exit 1
}

$ip = $null
foreach ($cand in $ips) {
    $out = & curl.exe -sS -o NUL -w "%{http_code}" --ssl-no-revoke --resolve "github.com:443:$cand" --max-time 8 https://github.com/ 2>$null
    if ("$out" -match '^[23]') {
        $ip = $cand
        break
    }
}
if (-not $ip) {
    Write-Host "没有可用 IP 能连上 github.com；请启动 Clash 后重试"
    exit 1
}
Write-Host "  使用 IP: $ip"

$hosts = Join-Path $env:SystemRoot "System32\drivers\etc\hosts"
$backup = Join-Path $env:TEMP "hosts.trailwise.bak"
Copy-Item -LiteralPath $hosts -Destination $backup -Force
$added = $false
try {
    if (-not (Select-String -LiteralPath $hosts -Pattern "TrailWise push \(temporary\)" -Quiet)) {
        Add-Content -LiteralPath $hosts -Value "$ip github.com # TrailWise push (temporary)" -Encoding ASCII
        $added = $true
    }
    ipconfig /flushdns | Out-Null
    Write-Host "[4/4] 重新推送..."
    $code = Push-Git
    if ($code -eq 0) { Write-Host "push OK" } else { Write-Host "push 失败 (exit $code)" }
} finally {
    Copy-Item -LiteralPath $backup -Destination $hosts -Force
    ipconfig /flushdns | Out-Null
    if ($added) { Write-Host "已恢复 hosts" }
}
exit $code
