; Inno Setup script for Character. Build with: ISCC /DVst3Dir=<path to "Character.vst3" folder> installer\Character.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\Character_artefacts\Release\VST3\Character.vst3"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{8C3F2A71-5B6E-4D19-9E27-1A4B7C9D2F63}
AppName=Character
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Character
DisableProgramGroupPage=yes
OutputBaseFilename=Character-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Character

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Character.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Character was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Character on any audio track or bus.
