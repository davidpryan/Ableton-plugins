; Inno Setup script for Kit Stepper. Build with: ISCC /DVst3Dir=<path to "Kit Stepper.vst3" folder> installer\KitStepper.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\KitStepper_artefacts\Release\VST3\Kit Stepper.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{3C7E9B41-58A2-4D6F-9E13-B4A07C2D5F86}
AppName=Kit Stepper
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Kit Stepper
DisableProgramGroupPage=yes
OutputBaseFilename=KitStepper-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\KitStepper

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Kit Stepper.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Kit Stepper was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
