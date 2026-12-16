; Inno Setup script for Field Recorder. Build with: ISCC /DVst3Dir=<path to "Field Recorder.vst3" folder> installer\FieldRecorder.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\FieldRecorder_artefacts\Release\VST3\Field Recorder.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{B7C41E92-3D5A-4F08-9E16-2A8D6C0F5B73}
AppName=Field Recorder
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Field Recorder
DisableProgramGroupPage=yes
OutputBaseFilename=FieldRecorder-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\FieldRecorder

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Field Recorder.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Field Recorder was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan). Load it on a MIDI track as an instrument; it plays as soon as the transport runs.
