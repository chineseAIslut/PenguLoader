#define MyAppName "Pengu Loader"
#define MyAppPublisher "Pengu Loader"
#define MyAppURL "https://github.com/chineseAIslut/PenguLoader"
#define MyAppExeName "Pengu Loader.exe"
#define MyAppCopyright "Copyright (C) Pengu Loader. All rights reserved."

#ifndef MyAppVersion
  #define Major
  #define Minor
  #define Rev
  #define Build
  #define MyAppVersion GetVersionComponents("..\bin\Pengu Loader.exe", Major, Minor, Rev, Build), Str(Major) + "." + Str(Minor) + "." + Str(Rev)
#endif

[Setup]
AppId={{3975A51B-215D-4331-A521-C54C85D1640F}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
VersionInfoCompany={#MyAppPublisher}
VersionInfoCopyright={#MyAppCopyright}
VersionInfoVersion={#MyAppVersion}
DefaultDirName={commonpf64}\{#MyAppName}
UsePreviousAppDir=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
LicenseFile=..\LICENSE
OutputDir=..\bin
OutputBaseFilename=pengu-loader-v{#MyAppVersion}-setup
SetupIconFile=..\loader\src-tauri\icons\icon.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Dirs]
Name: "{app}"; Permissions: everyone-full
Name: "{app}\plugins"; Permissions: everyone-full
Name: "{commonappdata}\{#MyAppName}"; Permissions: everyone-full; Flags: uninsneveruninstall
Name: "{commonappdata}\{#MyAppName}\plugins"; Permissions: everyone-full; Flags: uninsneveruninstall

[Files]
Source: "..\bin\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\bin\core.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace
Source: "..\bin\version"; DestDir: "{app}"; Flags: skipifsourcedoesntexist

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Icons]
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent runascurrentuser

[Code]
const
  IfeoKey = 'SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\LeagueClientUx.exe';

function InitializeUninstall(): Boolean;
var
  ResultCode: Integer;
  Debugger: String;
begin
  Exec(ExpandConstant('{app}\Pengu Loader.exe'), '--uninstall', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);

  if RegQueryStringValue(HKLM64, IfeoKey, 'Debugger', Debugger) then
  begin
    if Pos(LowerCase(ExpandConstant('{app}\core.dll')), LowerCase(Debugger)) > 0 then
      RegDeleteValue(HKLM64, IfeoKey, 'Debugger');
  end;

  Result := True;
end;
