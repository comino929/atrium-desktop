; Atrium fork installer: per-user, no administrator needed.
; Build with: "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" installer\atrium.iss
; (the Inno Setup 6 that winget installs per-user; a machine-wide copy works too)
; The app registers its own uninstaller (Atrium.exe --uninstall -> Uninstall.ps1), so this
; setup writes that same entry instead of shipping a second one.

#define AppName "Atrium"
#define AppVersion "3.0.0-fork.1"
#define AppPublisher "comino929"
#define AppExeName "Atrium.exe"
#define DistDir "..\dist\Atrium"

[Setup]
AppId={{6A1F4C2E-9D3B-4E77-8C51-2B0E7A5D9F31}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL=https://github.com/comino929/atrium-desktop
AppSupportURL=https://github.com/comino929/atrium-desktop/issues
DefaultDirName={code:DefaultInstallDir}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Atrium-{#AppVersion}-x64-setup
SetupIconFile=..\assets\atrium.ico
UninstallDisplayIcon={app}\{#AppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Uninstallable=no
CloseApplications=yes
RestartApplications=no
AllowNoIcons=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel1=欢迎安装 [name]
WelcomeLabel2=Atrium 是一个 Windows 11 的液态玻璃桌面外壳：玻璃任务栏、桌面小组件和舞台管理器。%n%n这一版按这台电脑（i5-4460 / HD 4600）做了低配适配：默认不抓屏，玻璃改映壁纸，录屏和 UU 远程都能看到它。%n%n继续请点“下一步”。
FinishedLabel=Atrium 已安装完成。设置在托盘图标的菜单里，也可以从开始菜单打开“Atrium 设置”。
SelectDirLabel3=安装程序会把 Atrium 装到下面的文件夹。

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加任务："; Flags: unchecked
Name: "runapp"; Description: "安装完成后启动 Atrium"; GroupDescription: "附加任务："; Flags: checkedonce

[Files]
Source: "{#DistDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Atrium"; Filename: "{app}\{#AppExeName}"
Name: "{group}\Atrium 设置"; Filename: "{app}\Settings\Atrium.Settings.exe"
Name: "{group}\卸载 Atrium"; Filename: "{app}\Uninstall.ps1"; Parameters: "-Uninstall"; IconFilename: "{app}\{#AppExeName}"
Name: "{userdesktop}\Atrium"; Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Registry]
; The same entry the app writes on start, so it shows in Settings > Apps right away.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "DisplayName"; ValueData: "Atrium"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "DisplayVersion"; ValueData: "{#AppVersion}"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "Publisher"; ValueData: "{#AppPublisher}"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "DisplayIcon"; ValueData: "{app}\{#AppExeName}"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "InstallLocation"; ValueData: "{app}"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: string; ValueName: "UninstallString"; ValueData: """{app}\{#AppExeName}"" --uninstall"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: dword; ValueName: "NoModify"; ValueData: "1"
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\Atrium"; ValueType: dword; ValueName: "NoRepair"; ValueData: "1"
; The app rewrites this on start (and removes it when startOnLogin is turned off); writing it
; here keeps logon start working before the first launch.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Atrium"; ValueData: """{app}\{#AppExeName}"""

[Run]
Filename: "{app}\{#AppExeName}"; Description: "启动 Atrium"; Flags: nowait postinstall skipifsilent; Tasks: runapp

[InstallDelete]
Type: filesandordirs; Name: "{app}\Settings"

[Code]
function DefaultInstallDir(Param: string): string;
begin
  if DirExists('D:\') then
    Result := 'D:\Programs\Atrium'
  else
    Result := ExpandConstant('{localappdata}\Programs\Atrium');
end;

procedure StopAtrium;
var
  ResultCode: Integer;
begin
  Exec('taskkill.exe', '/F /IM Atrium.Settings.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Exec('taskkill.exe', '/F /IM Atrium.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Sleep(500);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
    StopAtrium;
end;
