; Inno Setup script for the Aeth launcher. The plug-ins are not inside:
; Aeth downloads them from the signed online catalog.
;   iscc /DAppVersion=1.1.0 /DSourceDir=<folder with Aeth.exe> /DOutputDir=<out> Aeth.iss

#ifndef AppVersion
  #define AppVersion "1.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\Aeth"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{B3E7A9C1-4F2D-4E8B-A6D5-1C9F0E2B7A44}
AppName=Aeth
AppVersion={#AppVersion}
AppVerName=Aeth {#AppVersion}
AppPublisher=Aeth
DefaultDirName={autopf}\Aeth
DefaultGroupName=Aeth
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=Aeth-{#AppVersion}-Windows-Setup
SetupIconFile=aeth.ico
UninstallDisplayIcon={app}\Aeth.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Dirs]
; Aeth installs and updates plug-ins here without asking for admin rights each time
Name: "{commoncf64}\VST3\Aeth"; Permissions: users-modify

[Files]
Source: "{#SourceDir}\Aeth.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Aeth"; Filename: "{app}\Aeth.exe"
Name: "{autodesktop}\Aeth"; Filename: "{app}\Aeth.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Aeth.exe"; Description: "{cm:LaunchProgram,Aeth}"; Flags: nowait postinstall
