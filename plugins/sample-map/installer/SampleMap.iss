; Inno Setup script for Sample Map. Build with: ISCC /DVst3Dir=<path to "Sample Map.vst3" folder> installer\SampleMap.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\SampleMap_artefacts\Release\VST3\Sample Map.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5E1B7C42-9A3D-4F86-B2E1-7D04C6A9F318}
AppName=Sample Map
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Sample Map
DisableProgramGroupPage=yes
OutputBaseFilename=SampleMap-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Sample Map

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Sample Map.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Sample Map was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Sample Map on a MIDI track and click "Add folder" to map your samples.
