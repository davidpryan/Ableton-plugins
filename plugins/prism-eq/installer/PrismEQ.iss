; Inno Setup script for Prism EQ (VST3, 64-bit only)
; Build the plugin first (Release), then compile with:  ISCC /DVstSource="<path to Prism EQ.vst3>" PrismEQ.iss
#define MyAppName "Prism EQ"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
  #define VstSource "..\build\PrismEQ_artefacts\Release\VST3\Prism EQ.vst3"
#endif

[Setup]
AppId={{8C41D2B7-5E3A-4F1C-9B6D-2A7E0C13F5D8}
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
OutputBaseFilename=PrismEQ-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Prism EQ.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Prism EQ.vst3"
