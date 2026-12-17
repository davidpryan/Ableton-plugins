; Inno Setup script for Tessera (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Tessera"
#define MyAppVersion "1.1.0"
#define MyAppPublisher "Hearth Audio"
#ifndef VstSource
  #define VstSource "..\build\Tessera_artefacts\Release\VST3\Tessera.vst3"
#endif

[Setup]
AppId={{09BF62C0-E892-4D73-9736-271818BF6C53}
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
OutputBaseFilename=Tessera-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Tessera.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Tessera.vst3"
