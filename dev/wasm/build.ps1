param(
    [string]$Test = "render_test",
    [string]$Src = "",           # 直接指定源文件（本地编译服务用），给了就不查 $Test
    [string]$Out = "",
    [string]$Opt = "-O2",
    [switch]$Stats,
    [switch]$Scalar,
    [switch]$Legacy,
    [switch]$Check,              # 只做语法检查、不链接（本地编译服务的 /api/check）
    [string]$Cache = "",           # 核心源的对象缓存目录（本地编译服务用）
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
    # examples 已按目录分组：games / basics / pvz
    foreach ($sub in @("games", "basics", "pvz")) {
        $b = Join-Path $repo "examples\$sub\$name.cpp"
        if (Test-Path $b) { return $b }
    }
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

# 示例可以有子目录实现文件（如 examples/pvz/art/*.cpp）：一起编进同一个产物。
$extraSrcs = @()
$testDir = Split-Path $testSrc -Parent
$extraSrcs = @(Get-ChildItem (Join-Path $testDir "*") -Recurse -Filter "*.cpp" -ErrorAction SilentlyContinue |
                ForEach-Object FullName | Where-Object { $_ -ne $testSrc })
if ($extraSrcs.Count -gt 0) { $srcs += $extraSrcs }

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
    "-I", "$repo\examples",     # palette.h 在 examples/ 根下，示例在子目录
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


New-Item -ItemType Directory -Force (Split-Path $Out -Parent) | Out-Null
$log = Join-Path (Split-Path $Out -Parent) "build.log"

# ---------------------------------------------------------------- 对象缓存
# 本地编译服务每次只改用户那一个文件，却要重编 34 个核心源 —— 单次 15 秒大多花在这里。
# 给 -Cache 目录时，核心源先编成 .o 缓存起来，之后每次只编用户代码再链接，约 3 秒。
# 缓存按「源文件 + 修改时间 + 编译参数」的指纹失效，改了核心代码会自动重建。
if ($Cache -and $Src) {
    $objDir = $Cache
    New-Item -ItemType Directory -Force $objDir | Out-Null

    $core = @($srcs | Where-Object { $_ -ne $testSrc -and ($extraSrcs -notcontains $_) })
    $compileOnly = $flags | Where-Object { $_ -notmatch '^-s' }

    $fp = (($core | ForEach-Object { $_ + "|" + (Get-Item $_).LastWriteTimeUtc.Ticks }) -join ";") +
          "|" + ($flags -join " ")
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $fpHash = [System.BitConverter]::ToString($sha.ComputeHash(
        [System.Text.Encoding]::UTF8.GetBytes($fp))).Replace("-", "")

    $stampFile = Join-Path $objDir "stamp.txt"
    $stamp = if (Test-Path $stampFile) { (Get-Content $stampFile -Raw).Trim() } else { "" }

    if ($stamp -ne $fpHash) {
        Write-Host "编译核心源到对象缓存（首次或核心有改动）…"
        Remove-Item (Join-Path $objDir "*.o") -Force -ErrorAction SilentlyContinue
        $i = 0
        foreach ($s in $core) {
            $i++
            $o = Join-Path $objDir (("{0:D3}_" -f $i) + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".o")
            & $emcc @compileOnly "-c" $s "-o" $o *> $null
            if ($LASTEXITCODE -ne 0) {
                Write-Host "核心源编译失败：$s"
                # 让失败原因可见：重跑一次不过滤输出
                & $emcc @compileOnly "-c" $s "-o" $o
                exit 1
            }
        }
        Set-Content -Path $stampFile -Value $fpHash -NoNewline
    }

    $objs = @(Get-ChildItem $objDir -Filter "*.o" | Sort-Object Name | ForEach-Object FullName)
    Write-Host "emcc: $($objs.Count) 个缓存对象 + 1 个源文件 -> $Out"
    & $emcc @flags @objs $testSrc "-o" $Out *> $log
}
else {
    Write-Host "emcc: $($srcs.Count) sources -> $Out"
    & $emcc @flags @srcs "-o" $Out *> $log
}

$code = $LASTEXITCODE
$errs = Get-Content $log -ErrorAction SilentlyContinue | Select-String -Pattern "error:" -Context 0,2 | Select-Object -First 12
if ($errs) { $errs | ForEach-Object { $_.ToString() } }
Write-Host "exit=$code  (log: $log)"



