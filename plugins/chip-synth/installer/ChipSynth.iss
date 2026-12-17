; Inno Setup script for Chip Synth (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Chip Synth"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Chip Synth"
#ifndef VstSource
#define VstSource "..\build\ChipSynth_artefacts\Release\VST3\Chip Synth.vst3"
#endif

[Setup]
AppId={{5D27A9E4-3B16-4F82-8C70-A1E9B4D6F3C2}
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
OutputBaseFilename=ChipSynth-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Chip Synth.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Chip Synth.vst3"
