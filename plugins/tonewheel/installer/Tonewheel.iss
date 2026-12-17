; Inno Setup script for Tonewheel (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Tonewheel"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Tonewheel"
#ifndef VstSource
#define VstSource "..\build\Tonewheel_artefacts\Release\VST3\Tonewheel.vst3"
#endif

[Setup]
AppId={{3C9A5E17-62B4-4D8F-A1E0-95D7B4C2F618}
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
OutputBaseFilename=Tonewheel-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Tonewheel.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Tonewheel.vst3"
