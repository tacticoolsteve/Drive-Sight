; Inno Setup script for the Drive-Sight Windows installer.
; Built by .github/workflows/windows-release.yml.

#define MyAppName "Drive-Sight"
#define MyAppVersion "0.4.1"
#define MyAppPublisher "Drive-Sight"
#define MyAppExeName "DriveSight.exe"

[Setup]
AppId={{B1E4F87E-2A7B-4D3E-92E6-0B57D1D4C8A1}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\Drive-Sight
DefaultGroupName=Drive-Sight
DisableProgramGroupPage=yes
OutputDir=..\..\release
OutputBaseFilename=Drive-Sight-{#MyAppVersion}-Setup
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductVersion={#MyAppVersion}.0
SetupIconFile=..\..\src\app\assets\DriveSight.ico
UninstallDisplayIcon={app}\DriveSight.exe
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
CreateUninstallRegKey=not SkipRegistration
MinVersion=10.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\..\dist\Drive-Sight-{#MyAppVersion}-Windows-x64\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; Only remove files from the released Drive-Sight 0.3.1 client, never another vendor's DLL.
Type: files; Name: "{app}\NPClient64.dll"; Check: RetirePreviousClient
Type: files; Name: "{app}\client\NPClient.c"; Check: OldFile('client\NPClient.c', 'F7B6A9ECA4EC4FF76A0B1AC6AB431577FDA60FF0E32C641281520F2927FBEB59')
Type: files; Name: "{app}\client\LICENSE"; Check: OldFile('client\LICENSE', '230184F60BAE2FEAF244F10A8BAC053C8FF33A183BCC365B4D8B876D2B7F4809')
Type: files; Name: "{app}\client\README.md"; Check: OldFile('client\README.md', '29C299DB808B52B926FA06C817FD7048287F773AA1C8DE44ED79B911E47E0DAA')
Type: dirifempty; Name: "{app}\client"

[Icons]
Name: "{autoprograms}\Drive-Sight"; Filename: "{app}\DriveSight.exe"; Check: not SkipRegistration
Name: "{autodesktop}\Drive-Sight"; Filename: "{app}\DriveSight.exe"; Tasks: desktopicon; Check: not SkipRegistration

[Run]
Filename: "{app}\DriveSight.exe"; Description: "{cm:LaunchProgram,Drive-Sight}"; Flags: nowait postinstall skipifsilent; Check: not IsUpdate
Filename: "{app}\DriveSight.exe"; Flags: nowait runasoriginaluser; Check: IsUpdate

[Code]
function OldFile(Name, Expected: String): Boolean;
var
  FullPath: String;
begin
  FullPath := ExpandConstant('{app}\') + Name;
  Result := False;
  if FileExists(FullPath) then
    Result := CompareText(GetSHA256OfFile(FullPath), Expected) = 0;
end;

function RetirePreviousClient: Boolean;
var
  Location: String;
begin
  Result := False;
  if RegQueryStringValue(HKCU, 'Software\NaturalPoint\NATURALPOINT\NPClient Location', 'Path', Location) then
    if CompareText(AddBackslash(Location), ExpandConstant('{app}\')) = 0 then Exit;
  Result := OldFile('NPClient64.dll', '5652F58A2D1021EF08C877CAA9BC3F1A9F1C71BCEE25DDC3D609C443478BCD5E');
end;

function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:DRIVESIGHTUPDATE|0}') = '1';
end;

function SkipRegistration: Boolean;
begin
  Result := ExpandConstant('{param:NOREGISTRATION|0}') = '1';
end;
