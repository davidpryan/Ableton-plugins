; Inno Setup script for Glass Keys. Build with: ISCC /DVst3Dir=<path to "Glass Keys.vst3" folder> installer\GlassKeys.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\GlassKeys_artefacts\Release\VST3\Glass Keys.vst3"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{B7D2E4A1-3C5F-4E8B-9A6D-1F2E3D4C5B6A}
AppName=Glass Keys
AppVersion={#AppVersion}
AppPublisher=GlassKeysAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Glass Keys
DisableProgramGroupPage=yes
OutputBaseFilename=GlassKeys-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\GlassKeys

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Glass Keys.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Glass Keys was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan). It loads as an instrument on a MIDI track.
