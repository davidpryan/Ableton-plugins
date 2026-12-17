; Inno Setup script for Groove Lab. Build with: ISCC /DVst3Dir=<path to "Groove Lab.vst3" folder> installer\GrooveLab.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\GrooveLab_artefacts\Release\VST3\Groove Lab.vst3"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{8A2D7E14-3C59-4F0B-A6D1-5E9C20B7F143}
AppName=Groove Lab
AppVersion={#AppVersion}
AppPublisher=GrooveLab
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Groove Lab
DisableProgramGroupPage=yes
OutputBaseFilename=GrooveLab-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\GrooveLab

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Groove Lab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Groove Lab was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
