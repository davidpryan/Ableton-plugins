; Inno Setup script for FX X-Ray (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC.
#define MyAppName "FX X-Ray"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "FX X-Ray"
#ifndef VstSource
#define VstSource "..\build\FXXRay_artefacts\Release\VST3\FX X-Ray.vst3"
#endif

[Setup]
AppId={{9B4E21C7-6D38-4A15-B0F2-7C83E5A19D46}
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
OutputBaseFilename=FXXRay-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\FX X-Ray.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\FX X-Ray.vst3"
