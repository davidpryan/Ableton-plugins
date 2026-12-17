; Inno Setup script for Harmonic Synth (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Harmonic Synth"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Harmonic Synth"
#ifndef VstSource
#define VstSource "..\build\HarmonicSynth_artefacts\Release\VST3\Harmonic Synth.vst3"
#endif

[Setup]
AppId={{3B7D9E21-5C84-4A1F-B6E2-91D4C07A58F3}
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
OutputBaseFilename=HarmonicSynth-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Harmonic Synth.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Harmonic Synth.vst3"
