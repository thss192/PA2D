# 一键发布：打包 SDK zip + 编译安装器 + （可选）签名
#
# 用法：
#   powershell -File dev\tools\build_release.ps1 -Version 1.0.0-beta1
#   powershell -File dev\tools\build_release.ps1 -Version 1.0.0-beta1 -Sign -CertSubject "PrismArch"
#
# 产物：
#   dist\pa2d-<版本>-win64.zip                 免安装包（x64 + x86）
#   dev\installer\installer\pa2d-<版本>.exe        安装器（可选签名）
#   两者各打印 SHA256 —— zip 无法用 Authenticode 签名，只能靠哈希校验。

param(
    [string]$Version = "",
    [switch]$Sign,
    [string]$CertSubject = "",
    [string]$TimestampUrl = "http://timestamp.digicert.com"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

if (-not $Version) {
    $Version = (git -C $repo describe --tags --abbrev=0 2>$null)
    if (-not $Version) { $Version = "1.0.0-beta1" }
}
$Version = $Version.TrimStart("v")
Write-Host "==== 发布 PA2D $Version ====" -ForegroundColor Cyan
Write-Host ""

# ---------- 1) 打包 SDK ----------
Write-Host "[1/3] 打包 SDK ..." -ForegroundColor Yellow
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "package_sdk.ps1") -Version $Version
if ($LASTEXITCODE -ne 0) { throw "打包失败" }

$zip = Join-Path $repo "dist\pa2d-$Version-win64.zip"
if (-not (Test-Path $zip)) { throw "找不到 zip: $zip" }

# ---------- 2) 编译安装器 ----------
Write-Host ""
Write-Host "[2/3] 编译安装器 ..." -ForegroundColor Yellow
$iscc = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "找不到 ISCC.exe（需要 Inno Setup 6）" }

$iss = Join-Path $repo "dev\installer\installer.iss"
& $iscc $iss
if ($LASTEXITCODE -ne 0) { throw "安装器编译失败" }

$setup = Join-Path $repo "dev\installer\installer\pa2d-$Version.exe"
if (-not (Test-Path $setup)) { throw "找不到安装器产物: $setup" }

# ---------- 3) 签名（可选） ----------
Write-Host ""
Write-Host "[3/3] 签名 ..." -ForegroundColor Yellow
if ($Sign) {
    $signtool = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $signtool) { throw "找不到 signtool.exe（需要 Windows SDK）" }

    $args = @("sign", "/fd", "SHA256", "/td", $TimestampUrl, "/tr", $TimestampUrl)
    if ($CertSubject) { $args += @("/n", $CertSubject) } else { $args += @("/a") }
    $args += $setup

    & $signtool.FullName @args
    if ($LASTEXITCODE -ne 0) { throw "签名失败" }

    $s = Get-AuthenticodeSignature $setup
    Write-Host "  签名状态: $($s.Status)"
    if ($s.Status -ne "Valid") {
        Write-Host "  警告：签名未通过校验。自签名证书会显示 UnknownError/UntrustedRoot，" -ForegroundColor Yellow
        Write-Host "        只有购买的可信证书才会显示 Valid，也才不会触发 SmartScreen。" -ForegroundColor Yellow
    }
}
else {
    Write-Host "  跳过（加 -Sign 启用）" -ForegroundColor DarkGray
}

# ---------- 汇总 ----------
Write-Host ""
Write-Host "==== 产物 ====" -ForegroundColor Cyan
foreach ($f in @($zip, $setup)) {
    $item = Get-Item $f
    $hash = (Get-FileHash $f -Algorithm SHA256).Hash
    $sig = Get-AuthenticodeSignature $f
    Write-Host ""
    Write-Host ("  {0}" -f $item.Name)
    Write-Host ("    路径   : {0}" -f $f)
    Write-Host ("    体积   : {0} MB" -f [math]::Round($item.Length / 1MB, 2))
    Write-Host ("    SHA256 : {0}" -f $hash)
    $isZip = $item.Extension -eq ".zip"
    if ($isZip) {
        Write-Host "    签名   : 不适用（zip 不支持 Authenticode，靠上面的 SHA256 校验）" -ForegroundColor DarkGray
    } elseif ($sig.Status -eq "NotSigned") {
        Write-Host "    签名   : 未签名 —— 分发会触发 SmartScreen「未知发布者」" -ForegroundColor Yellow
    } else {
        Write-Host ("    签名   : {0}" -f $sig.Status)
    }
}
Write-Host ""
Write-Host "发布前记得把上面两个 SHA256 贴到下载页 / GitHub Release。" -ForegroundColor Yellow