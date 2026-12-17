; Inno Setup script for Lyric Pad (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Lyric Pad"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Lyric Pad"
#ifndef VstSource
#define VstSource "..\build\LyricPad_artefacts\Release\VST3\Lyric Pad.vst3"
#endif

[Setup]
AppId={{6F2D8B35-9A41-4E7C-B3D0-52C1A8E94F17}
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
OutputBaseFilename=LyricPad-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Lyric Pad.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Lyric Pad.vst3"
