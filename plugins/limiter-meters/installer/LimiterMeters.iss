; Inno Setup script for Limiter and Meters (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Limiter and Meters"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Limiter and Meters"
#ifndef VstSource
  #define VstSource "..\build\LimiterMeters_artefacts\Release\VST3\Limiter and Meters.vst3"
#endif

[Setup]
AppId={{8C3F5A12-4B7D-4E90-9A61-2D8E7F0B5C34}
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
OutputBaseFilename=LimiterMeters-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Limiter and Meters.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Limiter and Meters.vst3"
