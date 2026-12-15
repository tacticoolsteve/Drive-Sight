; Inno Setup script for the Drive-Sight Windows installer.
; Built by .github/workflows/windows-release.yml.

#define MyAppName "Drive-Sight"
#define MyAppVersion "0.1.0"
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
OutputBaseFilename=DriveSight-0.1.0-Setup
SetupIconFile=..\..\src\app\assets\DriveSight.ico
UninstallDisplayIcon={app}\DriveSight.exe
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\..\dist\DriveSight-0.1.0-win64\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Drive-Sight"; Filename: "{app}\DriveSight.exe"
Name: "{autodesktop}\Drive-Sight"; Filename: "{app}\DriveSight.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\DriveSight.exe"; Description: "{cm:LaunchProgram,Drive-Sight}"; Flags: nowait postinstall skipifsilent
