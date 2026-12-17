; Inno Setup script for Acoustic Body (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Acoustic Body"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Acoustic Body"
#ifndef VstSource
#define VstSource "..\build\AcousticBody_artefacts\Release\VST3\Acoustic Body.vst3"
#endif

[Setup]
AppId={{3D7E91A4-6B25-4C8F-A0D3-9F14B27C5E86}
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
OutputBaseFilename=AcousticBody-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Acoustic Body.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Acoustic Body.vst3"
