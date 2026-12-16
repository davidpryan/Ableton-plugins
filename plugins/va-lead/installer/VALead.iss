; Inno Setup script for VA Lead. Build with: ISCC /DVst3Dir=<path to "VA Lead.vst3" folder> installer\VALead.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\VALead_artefacts\Release\VST3\VA Lead.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5E2A91C4-7D36-4B1F-8A05-C3D7F2E98B41}
AppName=VA Lead
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=VA Lead
DisableProgramGroupPage=yes
OutputBaseFilename=VALead-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\VALead

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\VA Lead.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=VA Lead was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan). Load it on a MIDI track as an instrument.
