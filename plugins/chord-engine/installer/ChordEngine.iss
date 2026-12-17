; Inno Setup script for Chord Engine. Build with: ISCC /DVst3Dir=<path to "Chord Engine.vst3" folder> installer\ChordEngine.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\ChordEngine_artefacts\Release\VST3\Chord Engine.vst3"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{B7D2E4F1-3A6C-4E58-8F19-7C2D5A9E1B34}
AppName=Chord Engine
AppVersion={#AppVersion}
AppPublisher=ChordEngine
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Chord Engine
DisableProgramGroupPage=yes
OutputBaseFilename=ChordEngine-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\ChordEngine

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Chord Engine.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Chord Engine was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
