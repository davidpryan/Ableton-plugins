; Inno Setup script for Sub Swell. Build with: ISCC /DVst3Dir=<path to "Sub Swell.vst3" folder> installer\SubSwell.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\SubSwell_artefacts\Release\VST3\Sub Swell.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5C1E9B72-6D3A-4E88-B0F4-2A7D91C3E605}
AppName=Sub Swell
AppVersion={#AppVersion}
AppPublisher=SubSwell
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Sub Swell
DisableProgramGroupPage=yes
OutputBaseFilename=SubSwell-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\SubSwell

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Sub Swell.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Sub Swell was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
