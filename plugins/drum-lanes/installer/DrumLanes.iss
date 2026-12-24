; Inno Setup script for Drum Lanes (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC /DVstSource=<path to "Drum Lanes.vst3" folder>.
#define MyAppName "Drum Lanes"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\DrumLanes_artefacts\Release\VST3\Drum Lanes.vst3"
#endif

[Setup]
AppId={{9483281D-E520-4E7C-A2CD-132094185267}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
CreateAppDir=yes
Uninstallable=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=DrumLanes-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Drum Lanes.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Drum Lanes was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and press play.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Drum Lanes.vst3"
