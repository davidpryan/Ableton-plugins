; Inno Setup script for Mix and Master Assistant.
; Build with: ISCC /DVst3Dir=<path to "Mix and Master Assistant.vst3" folder> installer\MixMasterAssistant.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\MixMasterAssistant_artefacts\Release\VST3\Mix and Master Assistant.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{4E7B91C2-3A58-4F06-B8D1-6C2E9A07F145}
AppName=Mix and Master Assistant
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Mix and Master Assistant
DisableProgramGroupPage=yes
OutputBaseFilename=MixMasterAssistant-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Mix and Master Assistant

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Mix and Master Assistant.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Mix and Master Assistant was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then put it last on your Main track to master, or on any track to mix.
