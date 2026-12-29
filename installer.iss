; 老八决战裤衩 —— Inno Setup 安装包脚本
; 编译： "C:\Users\Administrator\Desktop\laoba_fix\build\inno\ISCC.exe" installer.iss

#define MyAppName "老八决战裤衩"
#define MyAppVersion "2.0"
#define MyAppPublisher "个人作品（原版：nafangmianbuxing）"
#define MyAppExeName "laoba.exe"

[Setup]
AppId={{8F3C1A62-5B7D-4E3A-9C21-2D5A7E1B0C34}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppComments=原仓库 github.com/nafangmianbuxing/laoba_vs_firecracker，Windows 修复版
DefaultDirName={autopf}\laoba_vs_firecracker
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
OutputDir=dist
OutputBaseFilename=laoba_vs_firecracker_setup_v2.0
SetupIconFile=src\app.ico
VersionInfoVersion=2.0.0.0
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription={#MyAppName} 安装程序

[Languages]
Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加任务："; Flags: checkedonce

[Files]
Source: "laoba.exe";       DestDir: "{app}"; Flags: ignoreversion
Source: "openal32.dll";    DestDir: "{app}"; Flags: ignoreversion
Source: "pic\*.png";       DestDir: "{app}\pic";   Flags: ignoreversion
Source: "sound\*.wav";     DestDir: "{app}\sound"; Flags: ignoreversion
Source: "font\game.ttf";   DestDir: "{app}\font";  Flags: ignoreversion
Source: "README.md";       DestDir: "{app}"; Flags: ignoreversion
Source: "build.ps1";       DestDir: "{app}"; Flags: ignoreversion
Source: "src\main.cpp";    DestDir: "{app}\src"; Flags: ignoreversion
Source: "src\main_original.cpp"; DestDir: "{app}\src"; Flags: ignoreversion
Source: "src\setjmp_shim.c";     DestDir: "{app}\src"; Flags: ignoreversion
Source: "src\app.rc";      DestDir: "{app}\src"; Flags: ignoreversion
Source: "src\app.ico";     DestDir: "{app}\src"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\卸载 {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "立即开始游戏"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\settings.cfg"
