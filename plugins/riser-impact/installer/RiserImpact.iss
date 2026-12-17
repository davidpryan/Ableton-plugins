; Inno Setup script for Riser and Impact (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Riser and Impact"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Riser and Impact"
#ifndef VstSource
#define VstSource "..\build\RiserImpact_artefacts\Release\VST3\Riser and Impact.vst3"
#endif

[Setup]
AppId={{8C4F1B27-3E96-4D5A-B7C0-52A9E6D13F48}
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
OutputBaseFilename=RiserImpact-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Riser and Impact.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Riser and Impact.vst3"
