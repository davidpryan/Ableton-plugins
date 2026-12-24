; Inno Setup script for Low Walker. Build with: ISCC /DVst3Dir=<path to "Low Walker.vst3" folder> installer\LowWalker.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\LowWalker_artefacts\Release\VST3\Low Walker.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5B7E0C3D-9A41-4E6B-8F22-1D4C7A9E6B30}
AppName=Low Walker
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Low Walker
DisableProgramGroupPage=yes
OutputBaseFilename=LowWalker-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\LowWalker

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Low Walker.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Low Walker was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
