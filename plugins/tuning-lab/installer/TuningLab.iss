; Inno Setup script for Tuning Lab (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Tuning Lab"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Tuning Lab"
#define VstSource "..\build\TuningLab_artefacts\Release\VST3\Tuning Lab.vst3"

[Setup]
AppId={{A93C41E7-2B58-4D0F-8E16-C47D5B9A3F02}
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
OutputBaseFilename=TuningLab-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Tuning Lab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Tuning Lab.vst3"
