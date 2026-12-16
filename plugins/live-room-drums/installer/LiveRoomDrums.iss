; Inno Setup script for Live Room Drums. Build with: ISCC /DVst3Dir=<path to "Live Room Drums.vst3" folder> installer\LiveRoomDrums.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\LiveRoomDrums_artefacts\Release\VST3\Live Room Drums.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{363C593A-B564-44E2-8CB1-DCE0DDF7E4D4}
AppName=Live Room Drums
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Live Room Drums
DisableProgramGroupPage=yes
OutputBaseFilename=LiveRoomDrums-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Live Room Drums

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Live Room Drums.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Live Room Drums was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Live Room Drums on a MIDI track.
