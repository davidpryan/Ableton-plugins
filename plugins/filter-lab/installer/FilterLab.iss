; Inno Setup script for Filter Lab (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Filter Lab"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Filter Lab"
#ifndef VstSource
#define VstSource "..\build\FilterLab_artefacts\Release\VST3\Filter Lab.vst3"
#endif

[Setup]
AppId={{8B4F2C17-3E6A-4D95-B1C8-5A07E9D32F64}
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
OutputBaseFilename=FilterLab-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Filter Lab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Filter Lab.vst3"
