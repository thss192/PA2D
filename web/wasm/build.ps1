param(
    [string]$Test = "render_test",
    [string]$Out = "",
    [string]$Opt = "-O2",
    [switch]$Stats,
    [switch]$Scalar,
    [switch]$Legacy,
    [string]$Emxx = "",
    [string]$Simde = ""
)
$ErrorActionPreference = "Continue"

# Resolve paths from this script: <repo>/web/wasm/build.ps1
$web  = $PSScriptRoot
$repo = Split-Path (Split-Path $web -Parent) -Parent

# 演示源码的位置：优先 web/wasm/test/，没有就去仓库的 examples/ 找。
# 这样 examples 里的小游戏可以直接编成 Web 演示，不用再复制一份源码。
function Resolve-TestSource([string]$name) {
    $a = Join-Path $web "test\$name.cpp"
    if (Test-Path $a) { return $a }
    $b = Join-Path $repo "examples\$name.cpp"
    if (Test-Path $b) { return $b }
    throw "找不到演示源码：$name（试过 web/wasm/test 与 examples）"
}
if (-not $Out) { $Out = Join-Path (Join-Path (Split-Path $web -Parent) "build") "$Test.js" }

# Emscripten / SIMDe locations: override via parameter or env var
if (-not $Emxx)  { $Emxx  = if ($env:EMXX)  { $env:EMXX }  else { "C:\emsdk\upstream\emscripten\em++.exe" } }
if (-not $Simde) { $Simde = if ($env:SIMDE) { $env:SIMDE } else { Join-Path (Split-Path $repo -Parent) "simde\simde-master" } }

$emcc  = $Emxx
$simde = $Simde
$srcs = @(
    "$repo\pa2d\src\buffer.cpp",
    "$repo\pa2d\src\buffer_blender.cpp",
    "$repo\pa2d\src\canvas.cpp",
    "$repo\pa2d\src\color.cpp",
    "$repo\pa2d\src\style.cpp",
    "$repo\pa2d\src\draw_text.cpp",   # [dsh] 跨平台排版层（换行/居中/自适应字号）
    "$repo\pa2d\src\internal\blend_utils.cpp"
)
$srcs += Get-ChildItem "$repo\pa2d\src\draw\*.cpp"     | ForEach-Object FullName
$srcs += Get-ChildItem "$repo\pa2d\src\geometry\*.cpp" | ForEach-Object FullName
$srcs += @(
    "$web\platform\text_web.cpp",
    "$web\platform\image_web.cpp",
    "$web\platform\version_web.cpp",
    "$web\platform\web_abi.cpp",
    "$web\platform\loop_web.cpp",
    (Resolve-TestSource $Test)
)

$flags = @(
    $Opt,
    "-std=c++17",
    "-include", "cstddef",
    "-include", "win32_types.h",
    "-Wno-deprecated-literal-operator",
    "-Wno-unknown-pragmas",
    "-I", "$repo\compat",      # [dsh] 共享的 SIMD 垫片（与 ARM/macOS 共用一份）
    "-I", "$web\compat",       # web 专有：win32_types.h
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

Write-Host "emcc: $($srcs.Count) sources -> $Out"
New-Item -ItemType Directory -Force (Split-Path $Out -Parent) | Out-Null
$log = Join-Path (Split-Path $Out -Parent) "build.log"
& $emcc @flags @srcs "-o" $Out *> $log
$code = $LASTEXITCODE
$errs = Get-Content $log | Select-String -Pattern "error:" -Context 0,2 | Select-Object -First 12
if ($errs) { $errs | ForEach-Object { $_.ToString() } }
Write-Host "exit=$code  (log: $log)"



