; Inno Setup script for Headphone Room (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Headphone Room"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Headphone Room"
#ifndef VstSource
#define VstSource "..\build\HeadphoneRoom_artefacts\Release\VST3\Headphone Room.vst3"
#endif

[Setup]
AppId={{4F7A2C91-3B6E-4D58-A1C4-8E25D97B0F63}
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
OutputBaseFilename=HeadphoneRoom-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Headphone Room.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Headphone Room.vst3"
