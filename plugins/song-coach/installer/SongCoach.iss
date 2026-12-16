; Inno Setup script for Song Coach. Build with: ISCC /DVst3Dir=<path to "Song Coach.vst3" folder> installer\SongCoach.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\SongCoach_artefacts\Release\VST3\Song Coach.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5E1C9A47-2B6D-4F83-A0C5-9D7E3B18F264}
AppName=Song Coach
AppVersion={#AppVersion}
AppPublisher=SongCoach
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Song Coach
DisableProgramGroupPage=yes
OutputBaseFilename=SongCoach-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\SongCoach

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Song Coach.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Song Coach was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
