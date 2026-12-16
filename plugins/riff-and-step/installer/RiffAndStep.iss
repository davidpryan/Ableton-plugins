; Inno Setup script for Riff and Step. Build with: ISCC /DVst3Dir=<path to "Riff and Step.vst3" folder> installer\RiffAndStep.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\RiffAndStep_artefacts\Release\VST3\Riff and Step.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{8C2D41B7-3E6A-4F19-A5D0-7B9E1C2F6A83}
AppName=Riff and Step
AppVersion={#AppVersion}
AppPublisher=RiffAndStep
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Riff and Step
DisableProgramGroupPage=yes
OutputBaseFilename=RiffAndStep-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\RiffAndStep

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Riff and Step.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Riff and Step was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
