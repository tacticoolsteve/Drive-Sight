; Inno Setup script for the Drive-Sight Windows installer.
; Built by .github/workflows/windows-release.yml.

#define MyAppName "Drive-Sight"
#define MyAppVersion "0.2.2"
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

[Icons]
Name: "{autoprograms}\Drive-Sight"; Filename: "{app}\DriveSight.exe"; Check: not SkipRegistration
Name: "{autodesktop}\Drive-Sight"; Filename: "{app}\DriveSight.exe"; Tasks: desktopicon; Check: not SkipRegistration

[Run]
Filename: "{app}\DriveSight.exe"; Description: "{cm:LaunchProgram,Drive-Sight}"; Flags: nowait postinstall skipifsilent; Check: not IsUpdate
Filename: "{app}\DriveSight.exe"; Flags: nowait runasoriginaluser; Check: IsUpdate

[Code]
function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:DRIVESIGHTUPDATE|0}') = '1';
end;

function SkipRegistration: Boolean;
begin
  Result := ExpandConstant('{param:NOREGISTRATION|0}') = '1';
end;
