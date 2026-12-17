; Inno Setup script for Vocal Slicer (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Vocal Slicer"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Vocal Slicer"
#ifndef VstSource
  #define VstSource "..\build\VocalSlicer_artefacts\Release\VST3\Vocal Slicer.vst3"
#endif

[Setup]
AppId={{B2D7A1F4-6C3E-4E58-A9B1-0F7C5D2E8A93}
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
OutputBaseFilename=VocalSlicer-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Vocal Slicer.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Vocal Slicer.vst3"
