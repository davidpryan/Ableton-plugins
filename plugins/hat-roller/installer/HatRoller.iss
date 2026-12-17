; Inno Setup script for Hat Roller. Build with: ISCC /DVst3Dir=<path to "Hat Roller.vst3" folder> installer\HatRoller.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\HatRoller_artefacts\Release\VST3\Hat Roller.vst3"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{6F3B2C1A-5D4E-4B7A-9C10-0A1B2C3D4E5F}
AppName=Hat Roller
AppVersion={#AppVersion}
AppPublisher=HatRoller
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Hat Roller
DisableProgramGroupPage=yes
OutputBaseFilename=HatRoller-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\HatRoller

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Hat Roller.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Hat Roller was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
