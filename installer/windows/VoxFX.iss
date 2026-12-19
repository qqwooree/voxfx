; Inno Setup script for the VoxFX Windows installer.
;   iscc /DAppVersion=1.0.0 /DSourceDir=<folder with .vst3 and .exe> /DOutputDir=<out> VoxFX.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\VoxFX-Windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{6F1C3A52-8D2E-4B7A-9E41-5C0D7A2B9F13}
AppName=VoxFX
AppVersion={#AppVersion}
AppVerName=VoxFX {#AppVersion}
AppPublisher=VoxFX
DefaultDirName={autopf}\VoxFX
DefaultGroupName=VoxFX
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=VoxFX-{#AppVersion}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=VoxFX {#AppVersion}

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 (VoxStutter, VoxRiser) -> Common Files\VST3"; Types: full custom
Name: "standalone"; Description: "Standalone apps"; Types: full

[Files]
Source: "{#SourceDir}\VoxStutter.vst3\*"; DestDir: "{commoncf64}\VST3\VoxStutter.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\VoxRiser.vst3\*";   DestDir: "{commoncf64}\VST3\VoxRiser.vst3";   Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\VoxStutter.exe";    DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceDir}\VoxRiser.exe";      DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\VoxStutter"; Filename: "{app}\VoxStutter.exe"; Components: standalone
Name: "{autoprograms}\VoxRiser";   Filename: "{app}\VoxRiser.exe";   Components: standalone

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\VoxStutter.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\VoxRiser.vst3"
