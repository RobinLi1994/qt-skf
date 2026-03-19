#define MyAppName "wekey-skf"
#define MyAppPublisher "TrustAsia"
#define MyAppExeName "wekey-skf.exe"

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

#ifndef SourceRoot
  #error SourceRoot is not defined. Pass /DSourceRoot=...
#endif

#ifndef DistDir
  #error DistDir is not defined. Pass /DDistDir=...
#endif

#ifndef OutputBaseFilename
  #define OutputBaseFilename "wekey-skf-windows-amd64-setup"
#endif

#ifndef VcRedistPath
  #error VcRedistPath is not defined. Pass /DVcRedistPath=...
#endif

#ifndef VcRedistFileName
  #error VcRedistFileName is not defined. Pass /DVcRedistFileName=...
#endif

[Setup]
AppId={{77F6C0B0-5749-40C1-BF94-08CB98D06EAA}
AppName={#MyAppName}
AppVersion={#AppVersion}
AppVerName={#MyAppName} {#AppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/ultra64
SolidCompression=yes
OutputDir={#SourceRoot}
OutputBaseFilename={#OutputBaseFilename}
SetupIconFile={#SourceRoot}\resources\icons\app.ico
WizardStyle=modern
PrivilegesRequired=admin
SetupLogging=yes
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加任务:"

[Files]
Source: "{#DistDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#VcRedistPath}"; Flags: dontcopy

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "启动 {#MyAppName}"; Flags: nowait postinstall skipifsilent

[Code]
var
  VcRuntimeError: string;

function IsVcRuntimeInstalled(): Boolean;
var
  Installed: Cardinal;
  Version: string;
begin
  Result := False;

  if not RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed) then
  begin
    Log('VC Runtime registry key not found: HKLM64\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64');
    exit;
  end;

  if Installed <> 1 then
  begin
    Log(Format('VC Runtime registry found but Installed=%d', [Installed]));
    exit;
  end;

  if not RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Version', Version) then
  begin
    Log('VC Runtime registry found but Version value is missing.');
    exit;
  end;

  Version := Trim(Version);
  if Version = '' then
  begin
    Log('VC Runtime registry found but Version value is empty.');
    exit;
  end;

  Log(Format('Detected Visual C++ Runtime version: %s', [Version]));
  Result := True;
end;

function EnsureVcRuntimeInstalled(): Boolean;
var
  ResultCode: Integer;
  RedistExe: string;
begin
  Result := False;
  VcRuntimeError := '';

  if IsVcRuntimeInstalled() then
  begin
    Result := True;
    exit;
  end;

  Log('Visual C++ Runtime not detected. Installing bundled redistributable.');
  ExtractTemporaryFile('{#VcRedistFileName}');
  RedistExe := ExpandConstant('{tmp}\{#VcRedistFileName}');

  if not FileExists(RedistExe) then
  begin
    VcRuntimeError := '未找到内置 Microsoft Visual C++ Runtime 安装程序，无法继续安装。';
    Log(VcRuntimeError);
    exit;
  end;

  if not Exec(RedistExe, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    VcRuntimeError := '无法启动内置 Microsoft Visual C++ Runtime 安装程序。';
    Log(VcRuntimeError);
    exit;
  end;

  Log(Format('vc_redist exited with code %d', [ResultCode]));

  if IsVcRuntimeInstalled() then
  begin
    if ResultCode = 3010 then
    begin
      Log('Visual C++ Runtime installed successfully and requested reboot. Continuing setup.');
    end;

    Result := True;
    exit;
  end;

  VcRuntimeError := Format('Microsoft Visual C++ Runtime 安装失败，退出码=%d。', [ResultCode]);
  Log(VcRuntimeError);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  NeedsRestart := False;

  if EnsureVcRuntimeInstalled() then
  begin
    Result := '';
    exit;
  end;

  Result := VcRuntimeError;
  if Result = '' then
  begin
    Result := '未能安装 Microsoft Visual C++ Runtime，安装已中止。';
  end;
end;
