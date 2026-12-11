; TowelOffice Inno Setup script (v0.1.0 foundation)
; Build via scripts/windows/build.ps1 or directly:
; ISCC /DAppVersion=0.1.0 /DStageDir=...\dist\stage /DOutputDir=...\dist\packages packaging\windows\toweloffice.iss

#ifndef AppVersion
#define AppVersion "0.1.0"
#endif

#ifndef StageDir
#define StageDir "..\..\dist\stage"
#endif

#ifndef OutputDir
#define OutputDir "..\..\dist\packages"
#endif

[Setup]
AppId={{C0B3A1F9-4D4E-4F2A-9D2B-0D6A8A0B1001}
AppName=TowelOffice
AppVersion={#AppVersion}
AppPublisher=TowelOffice
AppPublisherURL=https://github.com/toweloffice/toweloffice
AppSupportURL=https://github.com/toweloffice/toweloffice/issues
AppUpdatesURL=https://github.com/toweloffice/toweloffice/releases
DefaultDirName={autopf}\TowelOffice
DefaultGroupName=TowelOffice
DisableProgramGroupPage=yes
LicenseFile={#StageDir}\LICENSE.txt
OutputDir={#OutputDir}
OutputBaseFilename=TowelOffice-{#AppVersion}-windows-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
UninstallDisplayIcon={app}\towel-launcher.exe

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\TowelOffice Launcher"; Filename: "{app}\towel-launcher.exe"
Name: "{group}\TowelOffice Database"; Filename: "{app}\towel-database.exe"
Name: "{group}\TowelOffice Writer"; Filename: "{app}\towel-writer.exe"
Name: "{group}\TowelOffice Spreadsheet"; Filename: "{app}\towel-spreadsheet.exe"
Name: "{group}\TowelOffice Slideshow"; Filename: "{app}\towel-slideshow.exe"
Name: "{group}\TowelOffice Desktop Publishing"; Filename: "{app}\towel-desktop-publishing.exe"
Name: "{group}\TowelOffice Vector"; Filename: "{app}\towel-vector.exe"
Name: "{autodesktop}\TowelOffice"; Filename: "{app}\towel-launcher.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\towel-launcher.exe"; Description: "{cm:LaunchProgram,TowelOffice Launcher}"; Flags: nowait postinstall skipifsilent
