; Inno Setup script for Room Upright. Build with: ISCC /DVst3Dir=<path to "Room Upright.vst3" folder> installer\RoomUpright.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\RoomUpright_artefacts\Release\VST3\Room Upright.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{3C5939CC-DC91-43D4-8E07-A738A724E23D}
AppName=Room Upright
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Room Upright
DisableProgramGroupPage=yes
OutputBaseFilename=RoomUpright-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Room Upright

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Room Upright.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Room Upright was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Room Upright on a MIDI track.
