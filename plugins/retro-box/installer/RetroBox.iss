; Retro Box 1.1.0 - Inno Setup 6 installer script
; Installs the 64-bit VST3 bundle only. Build the Release target first:
;   cmake --build build --config Release --target RetroBox_VST3
; Compile this script with the Inno Setup compiler (ISCC.exe) from the installer folder.

#define MyAppName "Retro Box"
#define MyAppVersion "1.1.0"
#define MyAppPublisher "Retro Box"
#define MyAppBundle "RetroBox.vst3"

[Setup]
AppId={{DA9A1B78-4649-4F13-B1FC-7E24BF83CDA8}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion={#MyAppVersion}
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
Uninstallable=yes
UninstallDisplayName={#MyAppName} {#MyAppVersion}
OutputBaseFilename=RetroBox-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; 64-bit only
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin

[Files]
; The VST3 bundle is a folder, so copy its full contents recursively.
Source: "..\build\RetroBox_artefacts\Release\VST3\Retro Box.vst3\*"; DestDir: "{commoncf64}\VST3\{#MyAppBundle}"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#MyAppBundle}"
