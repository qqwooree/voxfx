; Inno Setup script for the Aeth launcher (with VoxStutter / VoxRiser inside).
;   iscc /DAppVersion=1.0.0 /DSourceDir=<folder with Aeth.exe and Plugins\> /DOutputDir=<out> Aeth.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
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

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
russian.InstallPlugins=Сразу установить плагины VST3 (VoxStutter, VoxRiser)
english.InstallPlugins=Install the VST3 plug-ins now (VoxStutter, VoxRiser)
russian.InstallingPlugins=Установка плагинов...
english.InstallingPlugins=Installing plug-ins...

[Tasks]
Name: "plugins"; Description: "{cm:InstallPlugins}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#SourceDir}\Aeth.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\Plugins\*"; DestDir: "{app}\Plugins"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Aeth"; Filename: "{app}\Aeth.exe"
Name: "{autodesktop}\Aeth"; Filename: "{app}\Aeth.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Aeth.exe"; Parameters: "--aeth-install-all"; StatusMsg: "{cm:InstallingPlugins}"; Tasks: plugins; Flags: runhidden waituntilterminated
Filename: "{app}\Aeth.exe"; Description: "{cm:LaunchProgram,Aeth}"; Flags: nowait postinstall skipifsilent
