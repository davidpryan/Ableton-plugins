; Inno Setup script for Tide Looper (VST3, 64-bit). Build with:
;   ISCC /DVst3Dir=<path to "Tide Looper.vst3" folder> installer\TideLooper.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\TideLooper_artefacts\Release\VST3\Tide Looper.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{B7D2E5A4-3C61-4F08-A9D3-6E1C0F2B8A57}
AppName=Tide Looper
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputBaseFilename=TideLooper-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayName=Tide Looper VST3

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Tide Looper.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Tide Looper.vst3"

[Messages]
FinishedLabel=Tide Looper was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan).
