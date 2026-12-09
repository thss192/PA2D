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

    # 编译服务目录（libpa2d*.a 与源码副本所在处；systemd 里写死的是 web2）
    [string]$RemoteCore = '/opt/pa2d-web2',

    # 留空则用 build.ps1 的默认值 / 环境变量 EMXX、SIMDE
    [string]$Emxx = '',
    [string]$Simde = ''
)

$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- 路径
$here = $PSScriptRoot                        # <repo>/dev/tools
$repo = Split-Path (Split-Path $here -Parent) -Parent
$website = Join-Path $repo 'dev\website'
$buildScript = Join-Path $repo 'dev\wasm\build.ps1'
$siteDir = Join-Path $website 'site'
$assetDir = Join-Path $siteDir 'assets\build'

# ---------------------------------------------------------------- 演示清单
# 站点上实际部署的演示；后缀由站点按浏览器能力选择（见 web/UPDATE.md）
# 站点的演示就是 examples/ 下这批统一风格的小游戏。
# build.ps1 会先在 dev/wasm/test/ 找，找不到就去 examples/ 找。
$demos = @(
    'snake', 'life', 'flappy', '2048', 'pong', 'minesweeper',
    'tictactoe', 'tetris', 'breakout', 'space', 'puzzle15', 'memory',
    'gomoku', 'maze', 'landing', 'sudoku', 'jump', 'tower', 'plants_vs_zombies', 'sprite_anim'
)
$variants = @(
    @{ Name = 'simd';   Suffix = '';        Switch = '' },
    @{ Name = 'scalar'; Suffix = '-scalar'; Switch = '-Scalar' },
    @{ Name = 'legacy'; Suffix = '-legacy'; Switch = '-Legacy' }
)

# 额外演示：原来的 kaleidoscope / game-loop 已经从站点撤下，不再构建。
$extraDemos = @()

function Write-Step($msg) { Write-Host "`n=== $msg ===" -ForegroundColor Cyan }
function Write-Ok($msg) { Write-Host "  [ok]   $msg" -ForegroundColor Green }
function Write-Warn2($msg) { Write-Host "  [warn] $msg" -ForegroundColor Yellow }
function Write-Err2($msg) { Write-Host "  [FAIL] $msg" -ForegroundColor Red }

# 送给 ssh 的脚本不能用 stdin：PowerShell 往原生进程的 stdin 写字符串时会
# 自动补 CRLF，远端每行末尾都多出一个 \r（systemctl 会报 Invalid unit name）。
# 改成 base64 走命令行参数，全程没有换行符。
function Send-Remote([string]$script) {
    $clean = ($script -replace "`r", '').TrimEnd()
    $b64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($clean))
    ssh -o BatchMode=yes $Server "echo $b64 | base64 -d | bash -s"
}

function Get-CoreNewest {
    $files = foreach ($p in @(
            (Join-Path $repo 'pa2d\src'),
            (Join-Path $repo 'pa2d\include'),
            (Join-Path $repo 'dev\wasm\test'))) {
            # 不包含 examples/：每个演示的源码在下面按名字单独算，
            # 否则新增一个示例会把所有老产物判成过期。
        if (Test-Path $p) { Get-ChildItem $p -Recurse -File -Include '*.cpp', '*.h' }
    }
    if (-not $files) { return $null }
    return ($files | Sort-Object LastWriteTime -Descending | Select-Object -First 1)
}

# 某个演示自己的源码路径（examples 已按目录分组）
function Get-DemoSource([string]$name) {
    foreach ($sub in @("games", "basics", "pvz", "")) {
        $p = if ($sub) { Join-Path $repo "examples\$sub\$name.cpp" } else { Join-Path $repo "examples\$name.cpp" }
        if (Test-Path $p) { return (Get-Item $p) }
    }
    return $null
}

# ================================================================ links
# 静态站没有构建期校验：删了文件却还有引用时，只有线上才会暴露成 404。
# 这一节把站点里所有 href / src / codeUrl 抽出来，逐个确认目标文件存在。
function Test-SiteLinks {
    Write-Step '检查站点内的链接与资源引用'

    # 这些不是「静态文件」，不参与存在性判断
    # 站点部署在域名下的 /new/，但仓库里它就是 siteDir 的根。绝对路径要先去掉这一层。
    $mount = '/new/'
    $outside = 0
    $skip = @('#', 'mailto:', 'javascript:', 'data:', 'tel:')

    $site = (Resolve-Path $siteDir).Path
    $problems = @()
    $external = New-Object 'System.Collections.Generic.HashSet[string]'
    $checked = 0

    $files = Get-ChildItem $siteDir -Recurse -File -Include '*.html', '*.js'
    foreach ($f in $files) {
        $text = [System.IO.File]::ReadAllText($f.FullName, [System.Text.Encoding]::UTF8)

        $refs = @()
        $refs += [regex]::Matches($text, '(?:href|src)\s*=\s*"([^"]+)"') | ForEach-Object { $_.Groups[1].Value }
        $refs += [regex]::Matches($text, "codeUrl:\s*'([^']+)'") | ForEach-Object { $_.Groups[1].Value }

        foreach ($r in $refs) {
            if (-not $r) { continue }
            $isSkip = $false
            foreach ($s in $skip) { if ($r.StartsWith($s)) { $isSkip = $true; break } }
            if ($isSkip) { continue }
            if ($r -match '^https?://') { [void]$external.Add($r); continue }

            # 去掉查询串与锚点
            $target = ($r -split '[?#]')[0]
            if (-not $target) { continue }

            # / 开头按站点根解析，其余相对当前文件
            if ($target.StartsWith($mount)) {
                $abs = Join-Path $site ($target.Substring($mount.Length))
            } elseif ($target.StartsWith('/')) {
                # 指向站点之外（域名根下的旧页面等），仓库里无法校验
                $outside++
                continue
            } else {
                $abs = Join-Path (Split-Path $f.FullName -Parent) $target
            }

            $abs = [System.IO.Path]::GetFullPath($abs)

            # 目录引用（../  ./docs/ 这类）按 index.html 判断
            if (Test-Path $abs -PathType Container) { $abs = Join-Path $abs 'index.html' }

            $checked++
            if (-not (Test-Path $abs -PathType Leaf)) {
                $problems += [pscustomobject]@{
                    Ref  = $r
                    From = ($f.FullName -replace [regex]::Escape($site + '\'), '')
                }
            }
        }
    }

    Write-Host ('  扫描 {0} 个文件 · 站内引用 {1} 处 · 站点外 {2} 处 · 外链 {3} 个' -f $files.Count, $checked, $outside, $external.Count)

    if ($problems.Count -eq 0) {
        Write-Ok '结论：站内引用全部有效'
        return $true
    }

    foreach ($g in ($problems | Group-Object From)) {
        Write-Err2 ('{0}:' -f $g.Name)
        foreach ($x in $g.Group) { Write-Host ('    断链 -> {0}' -f $x.Ref) -ForegroundColor DarkGray }
    }
    Write-Err2 ('结论：{0} 处断链，上传后线上会是 404' -f $problems.Count)
    return $false
}
# ================================================================ check
function Invoke-Check {
    Write-Step '检查产物是否跟得上核心源码'

    if (-not (Test-Path $assetDir)) { Write-Err2 "站点产物目录不存在：$assetDir"; return }

    $newest = Get-CoreNewest
    if (-not $newest) { Write-Err2 '找不到源码'; return }
    Write-Host ("  最新源码：{0}  ({1:yyyy-MM-dd HH:mm})" -f
        ($newest.FullName -replace [regex]::Escape($repo + '\'), ''), $newest.LastWriteTime)

    $stale = 0; $missing = 0; $fresh = 0

    # 期望的产物清单：主演示有 3 个变体，额外演示只有 base 名
    $expected = @()
    foreach ($d in $demos) { foreach ($v in $variants) { $expected += "$d$($v.Suffix)" } }
    $expected += $extraDemos

    # 每个演示只看它自己相关的源码：核心 + 它自己的 .cpp + palette.h。
    # 否则新增一个示例就会把所有老产物判成「过期」，被迫全量重编。
    $coreNewest = Get-CoreNewest
    $palette = Get-Item (Join-Path $repo "examples\palette.h") -ErrorAction SilentlyContinue

    foreach ($base in $expected) {
        $demoName = $base -replace '-(scalar|legacy)$', ''
        $demoSrc = Get-DemoSource $demoName
        $demoNewest = $coreNewest
        foreach ($cand in @($demoSrc, $palette)) {
            if ($cand -and $cand.LastWriteTime -gt $demoNewest.LastWriteTime) { $demoNewest = $cand }
        }
        foreach ($ext in @('js', 'wasm')) {
            $f = Join-Path $assetDir "$base.$ext"
            if (-not (Test-Path $f)) {
                Write-Err2 ("缺少产物：{0}" -f "$base.$ext"); $missing++
            }
            elseif ((Get-Item $f).LastWriteTime -lt $demoNewest.LastWriteTime) {
                Write-Warn2 ("过期：{0}  ({1:MM-dd HH:mm} < 源码)" -f "$base.$ext", (Get-Item $f).LastWriteTime)
                $stale++
            }
            else { $fresh++ }
        }
    }

    # 孤儿判断：任何不在期望清单里的产物
    $orphans = @(Get-ChildItem $assetDir -File -Filter '*.wasm' |
        Where-Object { $expected -notcontains $_.BaseName })
    foreach ($o in $orphans) {
        Write-Warn2 ("孤儿产物：{0}.wasm -- 站点在用，但仓库里没有对应源码，重建会丢" -f $o.BaseName)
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

    Write-Host ''
    [void](Test-SiteLinks)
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

    # 只出默认变体的额外演示
    foreach ($d in $extraDemos) {
        $outJs = Join-Path $assetDir "$d.js"
        $outWasm = Join-Path $assetDir "$d.wasm"
        Write-Host ("  [{0}] {1} " -f 'extra', $d) -NoNewline
        if ($DryRun) { Write-Host '(dry-run)' -ForegroundColor DarkGray; continue }
        Remove-Item $outJs, $outWasm -Force -ErrorAction SilentlyContinue
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        & $buildScript -Test $d -Out $outJs | Out-Null
        $sw.Stop()
        if (-not (Test-Path $outWasm) -or (Get-Item $outWasm).Length -eq 0) {
            throw "构建 $d 失败（产物未生成）"
        }
        $sz = [math]::Round((Get-Item $outWasm).Length / 1KB)
        Write-Host ("完成  {0} KB  {1:N1}s" -f $sz, $sw.Elapsed.TotalSeconds) -ForegroundColor Green
    }

    Write-Ok "已重建 $total + $($extraDemos.Count) 个产物 -> $assetDir"
}

# ================================================================ upload
function Invoke-Upload {
    Write-Step "上传到 $Server"

    # 代码页要读每个游戏的源码，先据此生成 assets/src/<id>.txt
    $srcDir = Join-Path $siteDir 'assets\src'
    New-Item -ItemType Directory -Force $srcDir | Out-Null
    foreach ($d in $demos) {
        # examples 按目录分组，按名字找
        $from = $null
        foreach ($sub in @("games", "basics", "pvz", "")) {
            $cand = if ($sub) { Join-Path $repo "examples\$sub\$d.cpp" } else { Join-Path $repo "examples\$d.cpp" }
            if (Test-Path $cand) { $from = $cand; break }
        }
        if (-not $from) { Write-Warn2 "缺少源码：examples/*/$d.cpp"; continue }
        $txt = [System.IO.File]::ReadAllText($from, [System.Text.Encoding]::UTF8)
        [System.IO.File]::WriteAllText((Join-Path $srcDir "$d.txt"), $txt,
            [System.Text.UTF8Encoding]::new($false))
    }
    Write-Host ("  已生成 {0} 个源码文本 -> assets/src/" -f $demos.Count)

    # 本机通常没有 rsync（Windows 只自带 ssh/scp/tar），统一用 tar 管道：
    #   tar -czf - -C <本地> .  |  ssh <server> "tar -xzf - -C <远端>"
    # pa2d/src 用「先解到 .new，再换名」的方式同步，保证不会出现半个目录。
    $items = @(
        @{ Desc = '站点';      Local = $siteDir;             Remote = "$RemoteSite";               Swapped = $false },
        @{ Desc = '核心源码';  Local = "$repo/pa2d/src";     Remote = "$RemoteCore/pa2d/src";      Swapped = $true  },
        @{ Desc = '头文件';    Local = "$repo/pa2d/include"; Remote = "$RemoteCore/pa2d/include";  Swapped = $false },
        # [dsh] 平台层已迁入 pa2d/src/platform/web，随「核心源码」一起上传
        @{ Desc = 'SIMD 垫片'; Local = "$repo/compat";       Remote = "$RemoteCore/compat";        Swapped = $false }
        @{ Desc = '服务端脚本'; Local = "$website/server";      Remote = "$RemoteCore";               Swapped = $false },
        @{ Desc = '示例配色头'; Local = "$repo/examples/palette.h"; Remote = "$RemoteCore/pa2d/include"; Swapped = $false; IsFile = $true }
    )

    foreach ($it in $items) {
        if (-not (Test-Path $it.Local)) { Write-Warn2 ("跳过（本地不存在）：{0}" -f $it.Local); continue }
        $label = $it.Local -replace [regex]::Escape($repo + '\'), ''
        Write-Host ("  {0}：{1} -> {2}:{3}" -f $it.Desc, $label, $Server, $it.Remote)

        if ($DryRun) { Write-Host '    (dry-run)' -ForegroundColor DarkGray; continue }

        if ($it.IsFile) {
            # 单个文件：以它所在目录为根打包，只传这一个文件
            $dir = Split-Path $it.Local -Parent
            $leaf = Split-Path $it.Local -Leaf
            $r = "set -e; mkdir -p '$($it.Remote)'; tar -xzf - -C '$($it.Remote)'"
            $cmdline = "tar -czf - -C `"$dir`" `"$leaf`" | ssh -o BatchMode=yes $Server `"$r`""
            & cmd /c $cmdline
            if ($LASTEXITCODE -ne 0) { throw "上传 $($it.Desc) 失败（exit $LASTEXITCODE）" }
            continue
        }

        if ($it.Swapped) {
            $remote = "set -e; rm -rf '$($it.Remote).new' '$($it.Remote).old'; mkdir -p '$($it.Remote).new'; tar -xzf - -C '$($it.Remote).new'; if [ -d '$($it.Remote)' ]; then mv '$($it.Remote)' '$($it.Remote).old'; fi; mv '$($it.Remote).new' '$($it.Remote)'"
        }
        else {
            $remote = "set -e; mkdir -p '$($it.Remote)'; tar -xzf - -C '$($it.Remote)'"
        }

        # 必须用 cmd /c 让管道留在 cmd 层：PowerShell 5.1 的管道会把二进制
        # 当字符串转码，tar 流会被破坏。
        $cmdline = "tar -czf - -C `"$($it.Local)`" . | ssh -o BatchMode=yes $Server `"$remote`""
        & cmd /c $cmdline
        if ($LASTEXITCODE -ne 0) { throw "上传 $($it.Desc) 失败（exit $LASTEXITCODE）" }
    }
    Write-Ok '上传完成'
}

# ================================================================ libs
function Invoke-Libs {
    Write-Step "在 $Server 上重建静态库"

    # 服务实际用的是 $RemoteCore/server.py（systemd 里写死的），
    # 对应的构建脚本是 build_core.sh <simd|scalar|legacy>。
    #
    # 用单引号 here-string：双引号里 $(...) 会被 PowerShell 本地执行，
    # 而这里的 $(systemctl ...) 是要在远端跑的。
    $remote = @'
set -e
cd __CORE__
bash build_core.sh simd
bash build_core.sh scalar
bash build_core.sh legacy
systemctl restart pa2d-compile
sleep 1
# restart 是异步的，紧接着查状态可能停在 deactivating/activating，重试几次；
# 最终状态只打印，不据此判定失败（库文件时间才是真凭据）。
for i in 1 2 3 4 5; do
  st=$(systemctl is-active pa2d-compile)
  [ "$st" = "active" ] && break
  sleep 1
done
echo "service: $st"
echo "--- 库文件时间 ---"
ls -l --time-style="+%m-%d %H:%M" libpa2d.a libpa2d-scalar.a libpa2d-legacy.a
'@
    $remote = $remote.Replace('__CORE__', $RemoteCore)

    if ($DryRun) {
        Write-Host '  (dry-run)'
        $remote -split "`n" | ForEach-Object { Write-Host "    $_" -ForegroundColor DarkGray }
        return
    }

    Send-Remote $remote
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
