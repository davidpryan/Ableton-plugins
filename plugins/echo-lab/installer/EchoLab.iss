; Inno Setup script for Echo Lab (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Echo Lab"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Echo Lab"
#ifndef VstSource
  #define VstSource "..\build\EchoLab_artefacts\Release\VST3\Echo Lab.vst3"
#endif

[Setup]
AppId={{2D9A7E41-6B3C-4F58-A1E2-7C5B0D8F9A13}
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
OutputBaseFilename=EchoLab-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Echo Lab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Echo Lab.vst3"
