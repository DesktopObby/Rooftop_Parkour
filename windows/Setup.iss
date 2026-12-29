[Setup]
AppId={{3DDBC8A1-1EA6-4EAB-AB34-E0CE9936BE7A}
AppName=Rooftop Parkour R30
AppVersion=1.5.1
AppPublisher=DesktopObby
DefaultDirName={localappdata}\Programs\Rooftop Parkour R30
DefaultGroupName=Rooftop Parkour R30
UninstallDisplayIcon={app}\RooftopParkour.exe
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
WizardStyle=modern
SetupIconFile=RooftopParkour.ico
OutputDir=build
OutputBaseFilename=Rooftop-Parkour-R30-Windows-x64-v1.5.1-Setup
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "build\app\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "build\MicrosoftEdgeWebview2Setup.exe"; Flags: dontcopy

[Icons]
Name: "{group}\Rooftop Parkour R30"; Filename: "{app}\RooftopParkour.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\Rooftop Parkour R30"; Filename: "{app}\RooftopParkour.exe"; WorkingDir: "{app}"

[Run]
Filename: "{app}\RooftopParkour.exe"; Description: "{cm:LaunchProgram,Rooftop Parkour R30}"; Flags: nowait postinstall skipifsilent

[Code]
function HasWebView2(): Boolean;
var
  Version: String;
  Key: String;
begin
  Key := 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  Result := (RegQueryStringValue(HKLM32, Key, 'pv', Version) and
    (Version <> '') and (Version <> '0.0.0.0')) or
    (RegQueryStringValue(HKCU, Key, 'pv', Version) and
    (Version <> '') and (Version <> '0.0.0.0'));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ExitCode: Integer;
begin
  Result := '';
  if HasWebView2() then Exit;
  ExtractTemporaryFile('MicrosoftEdgeWebview2Setup.exe');
  if not Exec(ExpandConstant('{tmp}\MicrosoftEdgeWebview2Setup.exe'), '/silent /install',
    '', SW_HIDE, ewWaitUntilTerminated, ExitCode) or (ExitCode <> 0) or not HasWebView2() then
    Result := 'Microsoft WebView2 Runtime 설치를 완료하지 못했습니다. 인터넷 연결을 확인한 뒤 다시 실행하세요.';
end;
