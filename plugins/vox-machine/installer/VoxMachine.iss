; Inno Setup script for Vox Machine. Build with: ISCC /DVst3Dir=<path to "Vox Machine.vst3" folder> installer\VoxMachine.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\VoxMachine_artefacts\Release\VST3\Vox Machine.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{3E9A7C51-2D4B-4F86-A1C3-9B5E7D2F4A18}
AppName=Vox Machine
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Vox Machine
DisableProgramGroupPage=yes
OutputBaseFilename=VoxMachine-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Vox Machine

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Vox Machine.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Vox Machine was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Vox Machine on your vocal track.
