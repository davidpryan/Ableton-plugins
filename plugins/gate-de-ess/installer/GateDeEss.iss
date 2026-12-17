; Inno Setup script for Gate and De-ess (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Gate and De-ess"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Gate and De-ess"
#ifndef VstSource
#define VstSource "..\build\GateDeEss_artefacts\Release\VST3\Gate and De-ess.vst3"
#endif

[Setup]
AppId={{B3A97E15-6D42-4C08-9F1E-7A5D2C8B40E3}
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
OutputBaseFilename=GateDeEss-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Gate and De-ess.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Gate and De-ess.vst3"
