; Inno Setup script for Strat Atmos.
; Build with: ISCC /DVst3Dir=<path to "Strat Atmos.vst3" folder> /DAppExe=<path to "Strat Atmos.exe"> installer\StratAtmos.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\StratAtmos_artefacts\Release\VST3\Strat Atmos.vst3"
#endif
#ifndef AppExe
  #define AppExe "..\build\StratAtmos_artefacts\Release\Standalone\Strat Atmos.exe"
#endif
#define AppVersion "1.1.0"

[Setup]
AppId={{D5DD3845-55CF-450B-A03C-7D2E874AC679}
AppName=Strat Atmos
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commonpf64}\OlAudio\Strat Atmos
DisableDirPage=yes
DefaultGroupName=Strat Atmos
DisableProgramGroupPage=yes
OutputBaseFilename=StratAtmos-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Strat Atmos

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "vst3"; Description: "VST3 plug-in only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (for Ableton Live)"; Types: full vst3 custom; Flags: fixed
Name: "app"; Description: "Standalone app (play through it without a DAW)"; Types: full

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Strat Atmos.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#AppExe}"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\Strat Atmos"; Filename: "{app}\Strat Atmos.exe"; Components: app

[Messages]
FinishedLabel=Strat Atmos was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Strat Atmos on the audio track your guitar is plugged into and arm or monitor the track.
