# 本地跑 PA2D 网页版
#
#   powershell -File dev\website\serve.ps1              # 有产物就直接起
#   powershell -File dev\website\serve.ps1 -Build       # 先构建 18 个游戏再起
#
# 为什么需要专门的脚本而不是「随便开个静态服务器」：
#   页面用 SharedArrayBuffer 在 worker 和主线程之间传像素，浏览器要求
#   跨源隔离（COOP/COEP），普通静态服务器不带这两个响应头，页面会直接白屏。
param(
    [int]$Port = 8099,
    [switch]$Build,
    [switch]$Quiet
)

$ErrorActionPreference = 'Stop'

$here = $PSScriptRoot                        # <repo>/dev/website
$repo = Split-Path (Split-Path $here -Parent) -Parent
$site = Join-Path $here 'site'
$assets = Join-Path $site 'assets\build'
$serveJs = Join-Path $repo 'dev\tools\serve.js'
$sync = Join-Path $repo 'dev\tools\sync-web.ps1'

Write-Host ''
Write-Host '  PA2D 本地网页版' -ForegroundColor Cyan
Write-Host ''

if (-not (Test-Path $site)) { throw "找不到站点目录：$site" }
if (-not (Test-Path $serveJs)) { throw "找不到静态服务器：$serveJs" }

# ---------------------------------------------------------------- 产物检查
$wasm = @(Get-ChildItem $assets -File -Filter '*.wasm' -ErrorAction SilentlyContinue)

if ($Build -or $wasm.Count -eq 0) {
    if ($wasm.Count -eq 0) {
        Write-Host '  演示产物还没构建（新克隆的仓库里是空的）。' -ForegroundColor Yellow
    } else {
        Write-Host ("  已有 {0} 个产物，按要求重新构建…" -f $wasm.Count)
    }
    Write-Host '  构建 18 个游戏 × 3 变体，约 10 分钟，需要 Emscripten。'
    Write-Host ''

    if (-not (Test-Path $sync)) { throw "找不到构建脚本：$sync" }
    & powershell -NoProfile -ExecutionPolicy Bypass -File $sync -Only build
    if ($LASTEXITCODE -ne 0) { throw '构建失败，先解决上面的报错' }

    $wasm = @(Get-ChildItem $assets -File -Filter '*.wasm' -ErrorAction SilentlyContinue)
    if ($wasm.Count -eq 0) {
        throw '构建结束但没有产物。确认 Emscripten 在 PATH 里（em++ --version），' +
              '或用 -Emxx 参数指定路径。'
    }
}

Write-Host ("  产物：{0} 个 .wasm" -f $wasm.Count) -ForegroundColor DarkGray

# ---------------------------------------------------------------- 找 node
$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) {
    throw '需要 Node.js 才能启动本地服务器（https://nodejs.org）。本脚本只用到它的 http 模块。'
}

Write-Host ''
Write-Host ("  打开： http://127.0.0.1:{0}/" -f $Port) -ForegroundColor Green
Write-Host '  停止： Ctrl+C' -ForegroundColor DarkGray
Write-Host ''
Write-Host '  提示：页面的「代码」标签和 Playground 需要编译服务，本地默认没有；' -ForegroundColor DarkGray
Write-Host '        18 个游戏是预编译好的，不受影响。' -ForegroundColor DarkGray
Write-Host ''

# serve.js 的参数顺序是 <端口> <站点根目录>
& $node.Source $serveJs $Port $site