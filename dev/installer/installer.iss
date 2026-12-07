#define SdkVersion "1.0.0-beta1"
#define SdkDir "..\..\dist\pa2d-" + SdkVersion + "-win64\sdk"

[Setup]
AppName=PA2D Graphics Library
AppVersion={#SdkVersion}
DefaultDirName={autopf}\PA2D
Uninstallable=yes
AppComments=同时提供 x64 与 x86(Win32) 库
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=yes
DisableFinishedPage=yes
AllowNoIcons=yes
Compression=lzma2
SolidCompression=yes
OutputDir=installer
OutputBaseFilename=pa2d-1.0.0-beta1
PrivilegesRequired=admin
WizardStyle=modern
WizardSizePercent=120,120
AppPublisher=PrismArch
AppPublisherURL=https://www.PrismArch.cn
AppSupportURL=https://www.PrismArch.cn
AppReadmeFile=https://github.com/thss192/PA2D
SetupIconFile=pa2d-icon.ico
WizardImageFile=pa2d-left.bmp
WizardSmallImageFile=pa2d-right.bmp
[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Files]
Source: "{#SdkDir}\include\pa2d.h"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#SdkDir}\lib\x64\pa2d.lib"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#SdkDir}\lib\x64\pa2dd.lib"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#SdkDir}\version.txt"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#SdkDir}\lib\x86\pa2d.lib"; DestDir: "{tmp}"; DestName: "pa2d_x86.lib"; Flags: dontcopy
Source: "{#SdkDir}\lib\x86\pa2dd.lib"; DestDir: "{tmp}"; DestName: "pa2dd_x86.lib"; Flags: dontcopy

[Code]
type
  TVSInfo = record
    DisplayName: string;
    Path: string;
    Edition: string;
    IsInstalled: Boolean;
    // UI 组件引用
    Panel: TPanel;
    StatusLabel: TNewStaticText;
    InstallBtn: TNewButton;
    UninstallBtn: TNewButton;
  end;

var
  VSList: array of TVSInfo;
  ManagerPage: TWizardPage;

// 辅助：打开链接
procedure OpenURL(Sender: TObject);
var
  ErrorCode: Integer;
begin
  ShellExecAsOriginalUser('open', 'https://www.PrismArch.cn', '', '', SW_SHOWNORMAL, ewNoWait, ErrorCode);
end;

// 辅助：创建链接标签
function CreateLinkLabel(ParentForm: TWinControl; LeftPos, TopPos: Integer; Caption: string; OnClickProc: TNotifyEvent): TNewStaticText;
begin
  Result := TNewStaticText.Create(ParentForm);
  Result.Parent := ParentForm;
  Result.Left := LeftPos;
  Result.Top := TopPos;
  Result.Font.Color := clBlue;
  Result.Font.Style := [fsUnderline];
  Result.Cursor := crHand;
  Result.Caption := Caption;
  Result.OnClick := OnClickProc;
end;
procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  Confirm := False; // 不显示确认对话框
end;
// 检测所有 VS 版本并存入 VSList 数组
procedure DetectAllVisualStudios();
var
  Versions: TArrayOfString;
  i, j: Integer;
  RegPath, DisplayName, InstallLocation: string;
  SubKeys: TArrayOfString;
  Index: Integer;
  FullPath: string;
begin
  SetArrayLength(VSList, 0);
  
  SetArrayLength(Versions, 4);
  Versions[0] := '2026';
  Versions[1] := '2022';
  Versions[2] := '2019';
  Versions[3] := '2017';
  
  if IsWin64 then
    RegPath := 'Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall'
  else
    RegPath := 'Software\Microsoft\Windows\CurrentVersion\Uninstall';
    
  if RegGetSubkeyNames(HKLM, RegPath, SubKeys) then
  begin
    for j := 0 to GetArrayLength(SubKeys) - 1 do
    begin
      DisplayName := '';
      if RegQueryStringValue(HKLM, RegPath + '\' + SubKeys[j], 'DisplayName', DisplayName) then
      begin
        for i := 0 to GetArrayLength(Versions) - 1 do
        begin
          if (Pos('Visual Studio', DisplayName) > 0) and (Pos(Versions[i], DisplayName) > 0) then
          begin
            InstallLocation := '';
            if RegQueryStringValue(HKLM, RegPath + '\' + SubKeys[j], 'InstallLocation', InstallLocation) and (InstallLocation <> '') then
            begin
              FullPath := AddBackslash(InstallLocation) + 'VC\Auxiliary\VS\';
              
              if DirExists(FullPath) then
              begin
                Index := GetArrayLength(VSList);
                SetArrayLength(VSList, Index + 1);
                
                VSList[Index].Path := FullPath;
                VSList[Index].DisplayName := DisplayName;
                VSList[Index].Edition := Versions[i];
                
                // 检查当前是否已安装 pa2d
                if FileExists(FullPath + 'include\pa2d.h') then
                  VSList[Index].IsInstalled := True
                else
                  VSList[Index].IsInstalled := False;
                  
                // 为了防止重复检测（不同注册表项指向同一路径），可以加额外的逻辑，这里暂略
              end;
            end;
          end;
        end;
      end;
    end;
  end;
end;

// 从 pa2d-version.txt 读出已安装的版本号
function GetInstalledVersion(BasePath: string): string;
var
  Lines: TArrayOfString;
  i: Integer;
  s: string;
begin
  Result := '';
  if not LoadStringsFromFile(BasePath + 'include\pa2d-version.txt', Lines) then Exit;
  for i := 0 to GetArrayLength(Lines) - 1 do
  begin
    s := Lines[i];
    if Pos('version', s) = 1 then
    begin
      Result := Trim(Copy(s, Pos(':', s) + 1, MaxInt));
      Exit;
    end;
  end;
end;
// 刷新单个 VS 条目的 UI 状态
procedure RefreshVSItemUI(Index: Integer);
begin
  if VSList[Index].IsInstalled then
  begin
    VSList[Index].StatusLabel.Caption := '状态: ✅ 已安装 (v' + GetInstalledVersion(VSList[Index].Path) + ')';
    VSList[Index].StatusLabel.Font.Color := $008000; // Green
    VSList[Index].InstallBtn.Caption := '更 新';
    VSList[Index].UninstallBtn.Enabled := True;
  end
  else
  begin
    VSList[Index].StatusLabel.Caption := '状态: ❌ 未安装';
    VSList[Index].StatusLabel.Font.Color := clRed;
    VSList[Index].InstallBtn.Caption := '安 装';
    VSList[Index].UninstallBtn.Enabled := False;
  end;
end;

// 点击安装/更新按钮
procedure OnInstallClick(Sender: TObject);
var
  Index: Integer;
  BasePath: string;
begin
  Index := TNewButton(Sender).Tag;
  BasePath := VSList[Index].Path;
  
  // 确保目录存在
  if not DirExists(BasePath + 'include') then ForceDirectories(BasePath + 'include');
  if not DirExists(BasePath + 'lib\x64') then ForceDirectories(BasePath + 'lib\x64');
  if not DirExists(BasePath + 'lib\x86') then ForceDirectories(BasePath + 'lib\x86');
  
  try
    // 从临时目录复制文件
    CopyFile(ExpandConstant('{tmp}\pa2d.h'), BasePath + 'include\pa2d.h', False);
    CopyFile(ExpandConstant('{tmp}\pa2d.lib'), BasePath + 'lib\x64\pa2d.lib', False);
    CopyFile(ExpandConstant('{tmp}\pa2dd.lib'), BasePath + 'lib\x64\pa2dd.lib', False);
    CopyFile(ExpandConstant('{tmp}\version.txt'), BasePath + 'include\pa2d-version.txt', False);
    CopyFile(ExpandConstant('{tmp}\pa2d_x86.lib'), BasePath + 'lib\x86\pa2d.lib', False);
    CopyFile(ExpandConstant('{tmp}\pa2dd_x86.lib'), BasePath + 'lib\x86\pa2dd.lib', False);
    
    VSList[Index].IsInstalled := True;
    RefreshVSItemUI(Index);
    MsgBox(VSList[Index].DisplayName + #13#10 + 'PA2D 库安装/更新成功！', mbInformation, MB_OK);
  except
    MsgBox('安装失败，请检查是否具有管理员权限。' + #13#10 + GetExceptionMessage, mbError, MB_OK);
  end;
end;

// 点击卸载按钮
procedure OnUninstallClick(Sender: TObject);
var
  Index: Integer;
  BasePath: string;
begin
  Index := TNewButton(Sender).Tag;
  BasePath := VSList[Index].Path;
  
  if MsgBox('确定要从以下环境移除 PA2D 吗？' + #13#10 + VSList[Index].DisplayName, mbConfirmation, MB_YESNO) = IDYES then
  begin
    try
      DeleteFile(BasePath + 'include\pa2d.h');
      DeleteFile(BasePath + 'lib\x64\pa2d.lib');
      DeleteFile(BasePath + 'lib\x64\pa2dd.lib');
      DeleteFile(BasePath + 'include\pa2d-version.txt');
      DeleteFile(BasePath + 'lib\x86\pa2d.lib');
      DeleteFile(BasePath + 'lib\x86\pa2dd.lib');
      
      VSList[Index].IsInstalled := False;
      RefreshVSItemUI(Index);
      MsgBox('卸载成功！', mbInformation, MB_OK);
    except
      MsgBox('卸载失败。' + #13#10 + GetExceptionMessage, mbError, MB_OK);
    end;
  end;
end;

procedure InitializeWizard();
var
  i: Integer;
  PanelHeight, PanelGap, StartTop: Integer;
  WelcomeText: TNewStaticText;
begin
// 修改欢迎页大标题
  WizardForm.WelcomeLabel1.Caption := '欢迎使用“PA2D v1.0.0-beta1”安装向导';
  
  // 修改详细介绍信息（支持用 #13#10 换行）
  WizardForm.WelcomeLabel2.Caption := 
    'PA2D 是一个基于cpu渲染硬件优化的C/C++图形渲染库。' + #13#10#13#10 +
    '它提供了简洁易用的接口，助力您快速开发图形应用程序。' + #13#10#13#10 +
    '本向导将帮助您安装、更新或移除 PA2D 库文件到选定的VS版本，此安装程序支持Visual Studio(2017~2026)的自动安装' + #13#10#13#10 +
    '更多帮助请访问 PrismArch.cn' + #13#10#13#10 +
    '点击“下一步”继续。';
    
    
  // 1. 解压文件到临时目录供后续操作使用
  ExtractTemporaryFile('pa2d.h');
  ExtractTemporaryFile('pa2d.lib');
  ExtractTemporaryFile('pa2dd.lib');

  // 2. 检测环境
  DetectAllVisualStudios();

  // 3. 构建自定义页面
  ManagerPage := CreateCustomPage(wpWelcome, 'Visual Studio 环境管理', '请选择要安装或卸载 PA2D 库的开发环境');
  
  WelcomeText := TNewStaticText.Create(ManagerPage);
  WelcomeText.Parent := ManagerPage.Surface;
  WelcomeText.Caption := '检测到系统中存在以下 Visual Studio 版本。您可以在此独立管理每个版本的库文件。';
  WelcomeText.Width := ManagerPage.SurfaceWidth;
  WelcomeText.Height := ScaleY(30);
  
  // --- 修改开始：移除 ScrollBox，直接计算位置 ---
  
  PanelHeight := ScaleY(70);
  PanelGap := ScaleY(5);
  // 起始高度在欢迎语下方
  StartTop := WelcomeText.Top + WelcomeText.Height + ScaleY(10);

  if GetArrayLength(VSList) = 0 then
  begin
    with TNewStaticText.Create(ManagerPage) do
    begin
      Parent := ManagerPage.Surface; // 直接挂载到 Surface
      Caption := '❌ 未检测到支持的 Visual Studio (2017/2019/2022/2026)。';
      Font.Color := clRed;
      Top := StartTop;
      Left := ScaleX(10);
      AutoSize := True;
    end;
  end;

  for i := 0 to GetArrayLength(VSList) - 1 do
  begin
    // 创建容器面板
    VSList[i].Panel := TPanel.Create(ManagerPage);
    with VSList[i].Panel do
    begin
      Parent := ManagerPage.Surface; // 修改：直接挂载到 Surface
      Left := ScaleX(0);             // 修改：左对齐
      Top := StartTop;
      Width := ManagerPage.SurfaceWidth; // 修改：使用全宽
      Height := PanelHeight;
      BevelOuter := bvNone;
      BorderStyle := bsSingle;
      Color := clWindow;
    end;

    // VS 名称标签
    with TNewStaticText.Create(ManagerPage) do
    begin
      Parent := VSList[i].Panel;
      Left := ScaleX(10);
      Top := ScaleY(10);
      Caption := VSList[i].DisplayName;
      Font.Style := [fsBold];
      Font.Size := 9;
    end;

    // 状态标签
    VSList[i].StatusLabel := TNewStaticText.Create(ManagerPage);
    with VSList[i].StatusLabel do
    begin
      Parent := VSList[i].Panel;
      Left := ScaleX(10);
      Top := ScaleY(40);
      Font.Size := 8;
    end;

    // 安装/更新 按钮
    VSList[i].InstallBtn := TNewButton.Create(ManagerPage);
    with VSList[i].InstallBtn do
    begin
      Parent := VSList[i].Panel;
      Width := ScaleX(80);
      Height := ScaleY(25);
      Left := VSList[i].Panel.Width - Width - ScaleX(100);
      Top := ScaleY(22);
      Tag := i; 
      OnClick := @OnInstallClick;
    end;

    // 卸载 按钮
    VSList[i].UninstallBtn := TNewButton.Create(ManagerPage);
    with VSList[i].UninstallBtn do
    begin
      Parent := VSList[i].Panel;
      Width := ScaleX(80);
      Height := ScaleY(25);
      Left := VSList[i].Panel.Width - Width - ScaleX(10);
      Top := ScaleY(22);
      Caption := '卸 载';
      Tag := i;
      OnClick := @OnUninstallClick;
    end;

    // 初始化显示状态
    RefreshVSItemUI(i);
    
    StartTop := StartTop + PanelHeight + PanelGap;
  end;
  
  // 底部链接
  CreateLinkLabel(ManagerPage.Surface, ScaleX(5), ManagerPage.SurfaceHeight - ScaleY(20), '🌐 访问 PA2D 官网', @OpenURL);
  
end;

// 跳过默认的完成页文本，因为我们在自定义页面已经完成了操作
function ShouldSkipPage(PageID: Integer): Boolean;
begin
  // 如果没有检测到 VS，或者用户只是管理完了，直接让用户可以点击 Finish
  Result := False;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = ManagerPage.ID then
  begin
    // --- 【管理页面】布局 ---
    WizardForm.NextButton.Caption := '关闭(&C)';
    
    // 强制显示所有按钮
    WizardForm.BackButton.Visible := True;
    WizardForm.NextButton.Visible := True;
    WizardForm.CancelButton.Visible := True;

    // 1. 先把 NextButton 放到最右侧（原取消按钮的位置）
    // 这里的 10 是右边距
    WizardForm.NextButton.Left := WizardForm.ClientWidth - WizardForm.NextButton.Width - ScaleX(10);
    
    // 2. 把真实的取消按钮藏起来（移到屏幕外），但保持 Visible 以维持红叉功能
    WizardForm.CancelButton.Left := ScaleX(-1000); 

    // 3. 把 BackButton 放在 NextButton 左边
    WizardForm.BackButton.Left := WizardForm.NextButton.Left - WizardForm.BackButton.Width - ScaleX(10);
  end
  else
  begin
    // --- 【欢迎页面/其他页面】恢复标准布局 ---
    
    // 1. 恢复文案
    WizardForm.NextButton.Caption := SetupMessage(msgButtonNext);
    
    // 2. 恢复取消按钮到最右侧
    WizardForm.CancelButton.Left := WizardForm.ClientWidth - WizardForm.CancelButton.Width - ScaleX(10);
    WizardForm.CancelButton.Visible := True;

    // 3. 恢复下一步按钮到取消按钮左侧
    WizardForm.NextButton.Left := WizardForm.CancelButton.Left - WizardForm.NextButton.Width - ScaleX(10);

    // 4. 恢复上一步按钮到下一步按钮左侧
    WizardForm.BackButton.Left := WizardForm.NextButton.Left - WizardForm.BackButton.Width - ScaleX(10);
  end;
end;

// ==================== 卸载清理 ====================
// 文件是通过 [Code] 复制到各 VS 目录的，Inno 的卸载器不会自动删除它们，
// 因此在卸载结束后手动清理检测到的所有 VS 安装。
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  i: Integer;
  BasePath: string;
begin
  if CurUninstallStep <> usPostUninstall then Exit;
  DetectAllVisualStudios();
  for i := 0 to GetArrayLength(VSList) - 1 do
  begin
    BasePath := VSList[i].Path;
    DeleteFile(BasePath + 'include\pa2d.h');
    DeleteFile(BasePath + 'include\pa2d-version.txt');
    DeleteFile(BasePath + 'lib\x64\pa2d.lib');
    DeleteFile(BasePath + 'lib\x64\pa2dd.lib');
    DeleteFile(BasePath + 'lib\x86\pa2d.lib');
    DeleteFile(BasePath + 'lib\x86\pa2dd.lib');
  end;
end;