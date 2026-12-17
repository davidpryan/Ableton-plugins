; Inno Setup script for Console Strip (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Console Strip"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Console Strip"
#ifndef VstSource
#define VstSource "..\build\ConsoleStrip_artefacts\Release\VST3\Console Strip.vst3"
#endif

[Setup]
AppId={{3D7A92C1-5B4E-4F86-A1D3-C69E07B42F15}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
CreateAppDir=yes
Uninstallable=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=ConsoleStrip-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Console Strip.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Console Strip.vst3"
