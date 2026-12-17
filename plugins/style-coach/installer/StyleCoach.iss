; Inno Setup script for Style Coach (VST3, 64-bit only)
; Build the plugin first (Release, into build/ at the repo root), then compile this script with ISCC.
#define MyAppName "Style Coach"
#define MyAppVersion "1.1.0"
#define MyAppPublisher "OlAudio"
#define VstSource "..\..\..\build\StyleCoach_artefacts\Release\VST3\Style Coach.vst3"

[Setup]
AppId={{9C4E2B71-5D3A-4F86-B1E0-7A2C64D9F3B5}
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
OutputBaseFilename=StyleCoach-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Style Coach.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Style Coach.vst3"
