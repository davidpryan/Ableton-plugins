; Inno Setup script for Dream Poly. Build with: ISCC /DVst3Dir=<path to "Dream Poly.vst3" folder> installer\DreamPoly.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\DreamPoly_artefacts\Release\VST3\Dream Poly.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{B7D41E92-3C5A-4F08-A6E1-92D0C7F5A318}
AppName=Dream Poly
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Dream Poly
DisableProgramGroupPage=yes
OutputBaseFilename=DreamPoly-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\DreamPoly

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Dream Poly.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Dream Poly was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan). Load it on a MIDI track as an instrument.
