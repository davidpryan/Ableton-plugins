; Inno Setup script for Keys and Frets Tutor (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "Keys and Frets Tutor"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Keys and Frets Tutor"
#ifndef VstSource
#define VstSource "..\build\KeysFretsTutor_artefacts\Release\VST3\Keys and Frets Tutor.vst3"
#endif

[Setup]
AppId={{B7E3A1D9-4C58-4F26-9A0E-61D2C8F5E7B4}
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
OutputBaseFilename=KeysFretsTutor-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Keys and Frets Tutor.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Keys and Frets Tutor.vst3"
