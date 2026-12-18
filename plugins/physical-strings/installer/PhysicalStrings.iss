; Inno Setup script for Physical Strings. Build with: ISCC /DVst3Dir=<path to "Physical Strings.vst3" folder> installer\PhysicalStrings.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\PhysicalStrings_artefacts\Release\VST3\Physical Strings.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{C7ACD159-4E6E-4146-BF88-BFF3EED44B85}
AppName=Physical Strings
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Physical Strings
DisableProgramGroupPage=yes
OutputBaseFilename=PhysicalStrings-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Physical Strings

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Physical Strings.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Physical Strings was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Physical Strings on a MIDI track.
