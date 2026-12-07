# 打包 PA2D 免安装 SDK（zip）
#
# 产物：
#   dist/pa2d-<版本>-win64/
#     sdk/include/pa2d.h
#     sdk/lib/x64/pa2d.lib       Release
#     sdk/lib/x64/pa2dd.lib      Debug
#     sdk/version.txt
#     template/                  可直接 F5 的 VS 工程 + CMake 工程
#     README.txt
#   dist/pa2d-<版本>-win64.zip
#
# 用法：powershell -File tools\package_sdk.ps1 [-Version 1.0.0-beta1]

param(
    [string]$Version = "",
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
$distRoot = Join-Path $repo "dist"

# ---------- 版本号 ----------
if (-not $Version) {
    $Version = (git -C $repo describe --tags --abbrev=0 2>$null)
    if (-not $Version) { $Version = "1.0.0-beta1" }
}
$Version = $Version.TrimStart("v")
Write-Host "打包版本: $Version"

# ---------- 构建（VS 多配置生成器，一次配置拿两套库） ----------
$buildDir = Join-Path $repo "out\vs-pkg"
if (-not (Test-Path (Join-Path $buildDir "CMakeCache.txt"))) {
    cmake -S $repo -B $buildDir -G "Visual Studio 17 2022" -A x64
    if ($LASTEXITCODE -ne 0) { throw "cmake 配置失败" }
}
foreach ($cfg in @("Release", "Debug")) {
    Write-Host "构建 pa2d [$cfg] ..."
    cmake --build $buildDir --config $cfg --target pa2d
    if ($LASTEXITCODE -ne 0) { throw "构建 $cfg 失败" }
}

$libRelease = Join-Path $buildDir "lib\Release\pa2d.lib"
$libDebug = Join-Path $buildDir "lib\Debug\pa2dd.lib"
foreach ($p in @($libRelease, $libDebug)) {
    if (-not (Test-Path $p)) { throw "缺少库文件: $p" }
}

# ---------- 组装 ----------
$name = "pa2d-$Version-win64"
$stage = Join-Path $distRoot $name
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }

$sdkInc = Join-Path $stage "sdk\include"
$sdkLib = Join-Path $stage "sdk\lib\x64"
$tplDir = Join-Path $stage "template"
New-Item -ItemType Directory -Force $sdkInc, $sdkLib, $tplDir | Out-Null

# 仓库约定：.h/.cpp 必须是 UTF-8 with BOM，否则 MSVC 会按 GBK 解析，
# 中文注释会吞掉换行导致语法错误。打包前先校验。
foreach ($src in @((Join-Path $repo "PA2D\include\pa2d.h"), (Join-Path $repo "tools\package\main.cpp"))) {
    $bytes = [System.IO.File]::ReadAllBytes($src)
    if (-not ($bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)) {
        throw "缺少 UTF-8 BOM: $src（MSVC 会按 GBK 解析而导致编译失败）"
    }
}

Copy-Item (Join-Path $repo "PA2D\include\pa2d.h") $sdkInc -Force
Copy-Item $libRelease (Join-Path $sdkLib "pa2d.lib") -Force
Copy-Item $libDebug (Join-Path $sdkLib "pa2dd.lib") -Force
# 模板只放工程文件，README 放在包根目录
foreach ($f in @("main.cpp", "CMakeLists.txt", "PA2DDemo.sln", "PA2DDemo.vcxproj")) {
    Copy-Item (Join-Path $repo "tools\package\$f") $tplDir -Force
}

# ---------- 版本标记 ----------
$commit = (git -C $repo rev-parse --short HEAD 2>$null)
if (-not $commit) { $commit = "unknown" }
$msvc = (Get-ChildItem "C:\Program Files\Microsoft Visual Studio\2022\*\VC\Tools\MSVC" -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1).Name
$stamp = @(
    "PA2D SDK",
    "version : $Version",
    "commit  : $commit",
    "built   : $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')",
    "arch    : x64",
    "msvc    : $msvc",
    "header  : sdk/include/pa2d.h",
    "libs    : sdk/lib/x64/pa2d.lib (Release), pa2dd.lib (Debug)"
) -join "`r`n"
$stampFile = Join-Path $stage "sdk\version.txt"
[System.IO.File]::WriteAllText($stampFile, $stamp, [System.Text.UTF8Encoding]::new($true))

Copy-Item (Join-Path $repo "tools\package\README.txt") (Join-Path $stage "README.txt") -Force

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
    "  {0,8:N0} B  {1}" -f $_.Length, $_.FullName.Substring($stage.Length + 1)
}