param(
    [string]$Test = "render_test",
    [string]$Src = "",           # 直接指定源文件（本地编译服务用），给了就不查 $Test
    [string]$Out = "",
    [string]$Opt = "-O2",
    [switch]$Stats,
    [switch]$Scalar,
    [switch]$Legacy,
    [switch]$Check,              # 只做语法检查、不链接（本地编译服务的 /api/check）
    [string]$Emxx = "",
    [string]$Simde = ""
)
$ErrorActionPreference = "Continue"

# Resolve paths from this script: <repo>/dev/wasm/build.ps1
$web  = $PSScriptRoot
$repo = Split-Path (Split-Path $web -Parent) -Parent

# 演示源码的位置：优先 dev/wasm/test/，没有就去仓库的 examples/ 找。
# 这样 examples 里的小游戏可以直接编成 Web 演示，不用再复制一份源码。
function Resolve-TestSource([string]$name) {
    $a = Join-Path $web "test\$name.cpp"
    if (Test-Path $a) { return $a }
    $b = Join-Path $repo "examples\$name.cpp"
    if (Test-Path $b) { return $b }
    throw "找不到演示源码：$name（试过 dev/wasm/test 与 examples）"
}
if (-not $Out) { $Out = Join-Path (Join-Path (Split-Path $web -Parent) "build") "$Test.js" }

# Emscripten / SIMDe locations: override via parameter or env var
if (-not $Emxx)  { $Emxx  = if ($env:EMXX)  { $env:EMXX }  else { "C:\emsdk\upstream\emscripten\em++.exe" } }
if (-not $Simde) { $Simde = if ($env:SIMDE) { $env:SIMDE } else { Join-Path (Split-Path $repo -Parent) "simde\simde-master" } }

$emcc  = $Emxx
$simde = $Simde
# 源码清单：与 pa2d/CMakeLists.txt 完全相同的目录结构，两边都靠 glob。
# 新增/移动源文件时不需要改任何清单 —— 这是「单一事实来源」的落地方式。
$srcs = @()
$srcs += Get-ChildItem "$repo\pa2d\src\*.cpp"              -File | ForEach-Object FullName
$srcs += Get-ChildItem "$repo\pa2d\src\draw\*.cpp"         -File | ForEach-Object FullName
$srcs += Get-ChildItem "$repo\pa2d\src\geometry\*.cpp"     -File | ForEach-Object FullName
$srcs += Get-ChildItem "$repo\pa2d\src\internal\*.cpp"     -File | ForEach-Object FullName
$srcs += Get-ChildItem "$repo\pa2d\src\platform\web\*.cpp" -File | ForEach-Object FullName
$testSrc = if ($Src) { (Resolve-Path $Src).Path } else { Resolve-TestSource $Test }
$srcs += @( $testSrc )

$flags = @(
    $Opt,
    "-std=c++17",
    "-include", "cstddef",
    "-include", "win32_types.h",
    "-Wno-deprecated-literal-operator",
    "-Wno-unknown-pragmas",
    "-I", "$repo\compat",      # [dsh] 共享的 SIMD 垫片（与 ARM/macOS 共用一份）
    "-I", "$repo\pa2d\src\platform\web",   # web 后端自己的头（win32_types.h 等）
    "-I", "$simde",
    "-I", "$repo\pa2d\include",
    "-I", "$repo\pa2d\src",
    "-DPA2D_TEXT_ENCODING_DEFAULT_UTF8",   # [dsh] Web 端默认 UTF-8（桌面端默认 ANSI）
    "-sNODERAWFS=1",
    "-sALLOW_MEMORY_GROWTH=1",
    "-sEXIT_RUNTIME=0",
    "-sINVOKE_RUN=0",
    "-sINITIAL_MEMORY=64MB",
    "-sSTACK_SIZE=4MB",
    "-sASSERTIONS=1",
    "-sEXPORTED_FUNCTIONS=['_main','_malloc','_free']"
)

if (-not ($Scalar -or $Legacy)) { $flags = @($Opt, "-msimd128") + ($flags | Select-Object -Skip 1) }
if ($Legacy) {
    # 无 SharedArrayBuffer 环境：用 asyncify 让出执行权，帧通过 postMessage 传递
    $flags += @("-DPA2D_LEGACY=1", "-sASYNCIFY=1", "-sASYNCIFY_STACK_SIZE=131072",
                "-sMIN_CHROME_VERSION=85", "-sMIN_SAFARI_VERSION=150000", "-sMIN_FIREFOX_VERSION=79")
}
if ($Stats) { $flags += @("-sASSERTIONS=0", "--profiling-funcs") }

# ---------------------------------------------------------------- 只查语法
# 本地编译服务的 /api/check 走这里：不编译 34 个核心源文件，只对这一个文件
# 做 -fsyntax-only，几秒钟就能把错误行号还给用户。
if ($Check) {
    $checkFlags = $flags | Where-Object { $_ -notmatch '^-s' }   # 语法检查用不到链接选项
    & $emcc @checkFlags "-fsyntax-only" $testSrc *> $log
    $code = $LASTEXITCODE
    Get-Content $log -ErrorAction SilentlyContinue | ForEach-Object { $_ }
    Write-Host "exit=$code"
    if ($code -ne 0) { exit $code }
    return
}


Write-Host "emcc: $($srcs.Count) sources -> $Out"
New-Item -ItemType Directory -Force (Split-Path $Out -Parent) | Out-Null
$log = Join-Path (Split-Path $Out -Parent) "build.log"
& $emcc @flags @srcs "-o" $Out *> $log
$code = $LASTEXITCODE
$errs = Get-Content $log | Select-String -Pattern "error:" -Context 0,2 | Select-Object -First 12
if ($errs) { $errs | ForEach-Object { $_.ToString() } }
Write-Host "exit=$code  (log: $log)"



