; Inno Setup script for Vocal Coach (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Vocal Coach"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Vocal Coach"
#ifndef VstSource
#define VstSource "..\build\VocalCoach_artefacts\Release\VST3\Vocal Coach.vst3"
#endif

[Setup]
AppId={{5E7A93C1-2B64-4D18-A0F5-9C3E71B8D246}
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
OutputBaseFilename=VocalCoach-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Vocal Coach.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Vocal Coach.vst3"
