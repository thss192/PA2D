# 打包 PA2D 免安装 SDK（zip，含 x64 与 x86）
#
# 产物：
#   dist/pa2d-<版本>-win64.zip
#     sdk/include/pa2d.h
#     sdk/lib/x64/pa2d.lib  pa2dd.lib      Release / Debug
#     sdk/lib/x86/pa2d.lib  pa2dd.lib      Release / Debug
#     sdk/version.txt
#     template/                            可直接 F5 的 VS 工程（x64 + Win32）+ CMake
#     README.txt
#
# 用法：powershell -File dev\tools\package_sdk.ps1 [-Version 1.0.0-beta1]

param(
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$distRoot = Join-Path $repo "dist"

# ---------- 版本号 ----------
if (-not $Version) {
    $Version = (git -C $repo describe --tags --abbrev=0 2>$null)
    if (-not $Version) { $Version = "1.0.0-beta1" }
}
$Version = $Version.TrimStart("v")
Write-Host "打包版本: $Version"

# ---------- 构建：x64 与 x86，各出 Release + Debug ----------
$archs = @(
    @{ Name = "x64"; Arg = "x64";   Dir = "out\vs-pkg" },
    @{ Name = "x86"; Arg = "Win32"; Dir = "out\vs-pkg-x86" }
)
$libs = @{}
foreach ($a in $archs) {
    $bd = Join-Path $repo $a.Dir
    if (-not (Test-Path (Join-Path $bd "CMakeCache.txt"))) {
        Write-Host "配置 $($a.Name) ..."
        cmake -S $repo -B $bd -A $a.Arg | Out-Null   # 不写 -G，跟随本机最新 VS
        if ($LASTEXITCODE -ne 0) { throw "cmake 配置失败: $($a.Name)" }
    }
    foreach ($cfg in @("Release", "Debug")) {
        Write-Host "构建 pa2d [$($a.Name)/$cfg] ..."
        cmake --build $bd --config $cfg --target pa2d | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "构建失败: $($a.Name)/$cfg" }
    }
    $rel = Join-Path $bd "lib\Release\pa2d.lib"
    $dbg = Join-Path $bd "lib\Debug\pa2dd.lib"
    foreach ($p in @($rel, $dbg)) {
        if (-not (Test-Path $p)) { throw "缺少库文件: $p" }
    }
    $libs[$a.Name] = @{ Release = $rel; Debug = $dbg }
}

# ---------- 组装 ----------
$name = "pa2d-$Version-win64"
$stage = Join-Path $distRoot $name
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }

$sdkInc = Join-Path $stage "sdk\include"
$tplDir = Join-Path $stage "template"
New-Item -ItemType Directory -Force $sdkInc, $tplDir | Out-Null

# 仓库约定：.h/.cpp 必须是 UTF-8 with BOM，否则 MSVC 会按 GBK 解析，
# 中文注释会吞掉换行导致语法错误。打包前先校验。
foreach ($src in @((Join-Path $repo "pa2d\include\pa2d.h"), (Join-Path $repo "dev\tools\package\main.cpp"))) {
    $bytes = [System.IO.File]::ReadAllBytes($src)
    if (-not ($bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)) {
        throw "缺少 UTF-8 BOM: $src（MSVC 会按 GBK 解析而导致编译失败）"
    }
}

Copy-Item (Join-Path $repo "pa2d\include\pa2d.h") $sdkInc -Force

foreach ($a in @("x64", "x86")) {
    $d = Join-Path $stage "sdk\lib\$a"
    New-Item -ItemType Directory -Force $d | Out-Null
    Copy-Item $libs[$a].Release (Join-Path $d "pa2d.lib") -Force
    Copy-Item $libs[$a].Debug (Join-Path $d "pa2dd.lib") -Force
}

# 模板只放工程文件，README 放在包根目录
foreach ($f in @("main.cpp", "CMakeLists.txt", "PA2DDemo.sln", "PA2DDemo.vcxproj")) {
    Copy-Item (Join-Path $repo "dev\tools\package\$f") $tplDir -Force
}

# ---------- 版本标记 ----------
$commit = (git -C $repo rev-parse --short HEAD 2>$null)
if (-not $commit) { $commit = "unknown" }
$msvc = (Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC" -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1).Name
$stamp = @(
    "PA2D SDK",
    "version : $Version",
    "commit  : $commit",
    "built   : $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')",
    "arch    : x64, x86",
    "msvc    : $msvc",
    "header  : sdk/include/pa2d.h",
    "libs    : sdk/lib/{x64,x86}/pa2d.lib (Release), pa2dd.lib (Debug)"
) -join "`r`n"
[System.IO.File]::WriteAllText((Join-Path $stage "sdk\version.txt"), $stamp, [System.Text.UTF8Encoding]::new($true))

Copy-Item (Join-Path $repo "dev\tools\package\README.txt") (Join-Path $stage "README.txt") -Force

# ---------- 打包 ----------
$zip = Join-Path $distRoot "$name.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal

# ---------- 报告 ----------
$zipSize = [math]::Round((Get-Item $zip).Length / 1MB, 2)
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Host ""
Write-Host "完成: $zip"
Write-Host "  体积   : $zipSize MB"
Write-Host "  SHA256 : $hash"

Write-Host ""
Get-ChildItem $stage -Recurse -File | ForEach-Object {
    "  {0,10:N0} B  {1}" -f $_.Length, $_.FullName.Substring($stage.Length + 1)
}