# ============================================================================
# Web 端同步脚本
#
# 绘图核心（pa2d/src/**）改动之后，Web 端有四处需要更新，漏一处就会出现
# "网页上还是旧效果"。这个脚本把四步串起来：
#
#   1. build   重建站点上的预编译演示（4 个 demo x simd/scalar/legacy）
#   2. upload  上传站点产物 + 同步服务器上的核心源码副本与头文件
#   3. libs    在服务器上重建三个静态库并重启编译服务
#   4. check   检查产物是否比核心源码旧、有没有孤儿产物
#
# 用法（Windows 默认执行策略会拦 .ps1，需要 Bypass）：
#   powershell -ExecutionPolicy Bypass -File sync-web.ps1                # 只看状态
#   powershell -ExecutionPolicy Bypass -File sync-web.ps1 -Only build    # 本机重建
#   powershell -ExecutionPolicy Bypass -File sync-web.ps1 -Only upload   # 只上传
#   powershell -ExecutionPolicy Bypass -File sync-web.ps1 -Only libs     # 只重建库
#   powershell -ExecutionPolicy Bypass -File sync-web.ps1 -Only all      # 全流程
#   追加 -DryRun 只打印将要做什么
# ============================================================================
param(
    [ValidateSet('check', 'build', 'upload', 'libs', 'all')]
    [string]$Only = 'check',

    [switch]$DryRun,

    # SSH 目标
    [string]$Server = 'root@051024.top',

    # 站点根目录（nginx 的 /new/ 指向这里）
    [string]$RemoteSite = '/home/prismarch/new',

    # 编译服务目录（libpa2d*.a 与源码副本所在处）
    [string]$RemoteCore = '/opt/pa2d-web',

    # 留空则用 build.ps1 的默认值 / 环境变量 EMXX、SIMDE
    [string]$Emxx = '',
    [string]$Simde = ''
)

$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- 路径
$here = $PSScriptRoot                        # <repo>/dev/tools
$repo = Split-Path (Split-Path $here -Parent) -Parent
$web = Join-Path $repo 'web'
$buildScript = Join-Path $web 'wasm\build.ps1'
$siteDir = Join-Path $web 'site'
$assetDir = Join-Path $siteDir 'assets\build'

# ---------------------------------------------------------------- 演示清单
# 站点上实际部署的演示；后缀由站点按浏览器能力选择（见 web/UPDATE.md）
$demos = @('demo', 'tour', 'game', 'image')
$variants = @(
    @{ Name = 'simd';   Suffix = '';        Switch = '' },
    @{ Name = 'scalar'; Suffix = '-scalar'; Switch = '-Scalar' },
    @{ Name = 'legacy'; Suffix = '-legacy'; Switch = '-Legacy' }
)

function Write-Step($msg) { Write-Host "`n=== $msg ===" -ForegroundColor Cyan }
function Write-Ok($msg) { Write-Host "  [ok]   $msg" -ForegroundColor Green }
function Write-Warn2($msg) { Write-Host "  [warn] $msg" -ForegroundColor Yellow }
function Write-Err2($msg) { Write-Host "  [FAIL] $msg" -ForegroundColor Red }

function Get-CoreNewest {
    $files = foreach ($p in @((Join-Path $repo 'pa2d\src'), (Join-Path $repo 'pa2d\include'))) {
        if (Test-Path $p) { Get-ChildItem $p -Recurse -File -Include '*.cpp', '*.h' }
    }
    if (-not $files) { return $null }
    return ($files | Sort-Object LastWriteTime -Descending | Select-Object -First 1)
}

# ================================================================ check
function Invoke-Check {
    Write-Step '检查产物是否跟得上核心源码'

    if (-not (Test-Path $assetDir)) { Write-Err2 "站点产物目录不存在：$assetDir"; return }

    $newest = Get-CoreNewest
    if (-not $newest) { Write-Err2 '找不到 pa2d/src 下的源码'; return }
    Write-Host ("  最新核心源码：{0}  ({1:yyyy-MM-dd HH:mm})" -f
        ($newest.FullName -replace [regex]::Escape($repo + '\'), ''), $newest.LastWriteTime)

    $stale = 0; $missing = 0; $fresh = 0
    foreach ($d in $demos) {
        foreach ($v in $variants) {
            $base = "$d$($v.Suffix)"
            foreach ($ext in @('js', 'wasm')) {
                $f = Join-Path $assetDir "$base.$ext"
                if (-not (Test-Path $f)) {
                    Write-Err2 ("缺少产物：{0}" -f "$base.$ext"); $missing++
                }
                elseif ((Get-Item $f).LastWriteTime -lt $newest.LastWriteTime) {
                    Write-Warn2 ("过期：{0}  ({1:MM-dd HH:mm} < 源码)" -f "$base.$ext", (Get-Item $f).LastWriteTime)
                    $stale++
                }
                else { $fresh++ }
            }
        }
    }

    $orphans = @(Get-ChildItem $assetDir -File -Filter '*.wasm' |
        Where-Object { $_.BaseName -notmatch '^(demo|tour|game|image)(-scalar|-legacy)?$' })
    foreach ($o in $orphans) {
        Write-Warn2 ("孤儿产物：{0}.wasm —— 站点在用，但仓库里没有对应源码，重建会丢" -f $o.BaseName)
    }

    Write-Host ''
    if ($missing -or $stale) {
        Write-Err2 ("结论：需要重建（缺失 {0}，过期 {1}，最新 {2}）" -f $missing, $stale, $fresh)
        Write-Host '  运行：-Only all' -ForegroundColor Yellow
    }
    else {
        Write-Ok ("结论：{0} 个产物全部新于核心源码" -f $fresh)
        if ($orphans.Count -gt 0) { Write-Warn2 ("另有 {0} 个孤儿产物，注意别丢" -f $orphans.Count) }
    }
}

# ================================================================ build
function Invoke-Build {
    Write-Step '重建站点演示（本机）'

    if (-not (Test-Path $buildScript)) { throw "找不到 $buildScript" }
    New-Item -ItemType Directory -Force $assetDir | Out-Null

    # build.ps1 不返回退出码（只打印 exit=），所以在本进程内调用，
    # 再检查产物是否真的生成，并用 build.log 里的 error: 给出失败原因。
    $total = $demos.Count * $variants.Count
    $i = 0

    foreach ($d in $demos) {
        foreach ($v in $variants) {
            $i++
            $base = "$d$($v.Suffix)"
            $outJs = Join-Path $assetDir "$base.js"
            $outWasm = Join-Path $assetDir "$base.wasm"
            Write-Host ("  [{0}/{1}] {2} " -f $i, $total, $base) -NoNewline

            if ($DryRun) { Write-Host '(dry-run)' -ForegroundColor DarkGray; continue }

            # 先删旧产物，避免构建失败时把上次的结果误当成本次的
            Remove-Item $outJs, $outWasm -Force -ErrorAction SilentlyContinue

            $extra = @{ Test = $d; Out = $outJs }
            if ($v.Switch) { $extra[$v.Switch.TrimStart('-')] = $true }
            if ($Emxx) { $extra['Emxx'] = $Emxx }
            if ($Simde) { $extra['Simde'] = $Simde }

            $sw = [System.Diagnostics.Stopwatch]::StartNew()
            & $buildScript @extra | Out-Null
            $sw.Stop()

            if (-not (Test-Path $outWasm) -or (Get-Item $outWasm).Length -eq 0) {
                Write-Host '失败' -ForegroundColor Red
                $logPath = Join-Path $assetDir 'build.log'
                if (Test-Path $logPath) {
                    Get-Content $logPath | Select-String -Pattern 'error:' -Context 0, 2 |
                        Select-Object -First 8 | ForEach-Object { Write-Host "    $_" -ForegroundColor DarkRed }
                }
                throw "构建 $base 失败（产物未生成）"
            }

            $sz = [math]::Round((Get-Item $outWasm).Length / 1KB)
            Write-Host ("完成  {0} KB  {1:N1}s" -f $sz, $sw.Elapsed.TotalSeconds) -ForegroundColor Green
        }
    }
    Write-Ok "已重建 $total 个产物 -> $assetDir"
}

# ================================================================ upload
function Invoke-Upload {
    Write-Step "上传到 $Server"

    $pairs = @(
        @{ Desc = '站点';       Src = "$siteDir/";           Dst = "${Server}:$RemoteSite/";              Recursive = $true; Delete = $false },
        @{ Desc = '核心源码';   Src = "$repo/pa2d/src/";     Dst = "${Server}:$RemoteCore/pa2d/src/";     Recursive = $true; Delete = $true },
        @{ Desc = '头文件';     Src = "$repo/pa2d/include/"; Dst = "${Server}:$RemoteCore/pa2d/include/"; Recursive = $true; Delete = $false },
        @{ Desc = '平台层';     Src = "$web/wasm/platform/"; Dst = "${Server}:$RemoteCore/wasm/platform/"; Recursive = $true; Delete = $false },
        @{ Desc = 'SIMD 垫片';  Src = "$repo/compat/";       Dst = "${Server}:$RemoteCore/compat/";       Recursive = $true; Delete = $false }
    )

    foreach ($p in $pairs) {
        $args = @('-az')
        if ($p.Delete) { $args += '--delete' }
        Write-Host ("  {0}：{1} -> {2}" -f $p.Desc, ($p.Src -replace [regex]::Escape($repo + '\'), ''), $p.Dst)
        if ($DryRun) { Write-Host '    (dry-run)' -ForegroundColor DarkGray; continue }
        & rsync @args $p.Src $p.Dst
        if ($LASTEXITCODE -ne 0) { throw "rsync $($p.Desc) 失败（exit $LASTEXITCODE）" }
    }
    Write-Ok '上传完成'
}

# ================================================================ libs
function Invoke-Libs {
    Write-Step "在 $Server 上重建静态库"

    $remote = "set -e`ncd $RemoteCore`nbash build_core.sh`nbash build_core_scalar.sh`nbash build_core_legacy.sh`nsystemctl restart pa2d-compile`nsleep 1`nsystemctl is-active pa2d-compile"
    Write-Host '  build_core.sh / build_core_scalar.sh / build_core_legacy.sh + 重启 pa2d-compile'

    if ($DryRun) {
        Write-Host '    (dry-run)' -ForegroundColor DarkGray
        $remote -split "`n" | ForEach-Object { Write-Host "    $_" -ForegroundColor DarkGray }
        return
    }

    $remote | ssh $Server 'bash -s'
    if ($LASTEXITCODE -ne 0) { throw "远程重建失败（exit $LASTEXITCODE）" }
    Write-Ok '静态库已重建，编译服务已重启'
}

# ================================================================ main
Write-Host "PA2D Web 同步  (Only=$Only$(if ($DryRun) { ', DryRun' }))" -ForegroundColor White

switch ($Only) {
    'check' { Invoke-Check }
    'build' { Invoke-Build }
    'upload' { Invoke-Upload }
    'libs' { Invoke-Libs }
    'all' {
        Invoke-Build
        Invoke-Upload
        Invoke-Libs
        Invoke-Check
    }
}

Write-Host ''