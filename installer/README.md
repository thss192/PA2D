# PA2D 安装器（Inno Setup）

把 `pa2d.h` + `pa2d.lib` + `pa2dd.lib` 复制进每个已安装 Visual Studio 的
`VC\Auxiliary\VS\` 目录，实现「新建工程直接 `#include <pa2d.h>`」的零配置体验。

## 它做了什么

1. 枚举已安装的 VS（2017 / 2019 / 2022 / 2026）
2. 列出每个实例，提供「安装 / 更新 / 卸载」按钮
3. 复制三个文件到 `<VS>\VC\Auxiliary\VS\{include,lib\x64}\`
4. 同时写入 `include\pa2d-version.txt`，界面上显示已装的版本号

## 构建

安装器不自己带文件，**必须先从仓库根目录产出 SDK**：

```powershell
# 1) 产出 dist/pa2d-<版本>-win64/sdk（含 pa2d.h、两个 lib、version.txt）
powershell -File tools\package_sdk.ps1

# 2) 编译安装器（需要 Inno Setup 6）
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\installer.iss
```

产物：`installer\installer\pa2d-<版本>.exe`

改版本号时同步两处：`installer.iss` 顶部的 `#define SdkVersion`，
以及 `tools/package_sdk.ps1` 的 `-Version` 参数。

## 已知限制

| 限制 | 说明 |
|---|---|
| **仅 x64** | 只提供 `lib\x64`。VS 里选 Win32/Win32 平台会链接失败 |
| **需要管理员** | 写入 `Program Files` 下的 VS 安装目录 |
| **VS 修复可能重置** | 用 VS Installer「修复」后，`VC\Auxiliary\VS` 下的文件可能被清理，需要重装 |
| **未签名** | 分发时会触发 SmartScreen「未知发布者」警告，建议购买代码签名证书后再发布 |

## 与免安装包的关系

`tools/package_sdk.ps1` 同时产出 **免安装 zip**（`dist/pa2d-<版本>-win64.zip`），
里面是同一份 SDK 加一个可以直接 F5 的示例工程。

对「不确定安装程序是否安全」的用户，**优先推荐免安装 zip**——它不含任何可执行
安装程序，解压即用，也不需要管理员权限。安装器是给想要全局 `#include` 的人准备的
可选路径。