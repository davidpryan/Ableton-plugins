; Inno Setup script for Drum Terrain (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC /DVstSource=<path to "Drum Terrain.vst3" folder>.
#define MyAppName "Drum Terrain"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\DrumTerrain_artefacts\Release\VST3\Drum Terrain.vst3"
#endif

[Setup]
AppId={{54C42819-9C42-4DE4-92B2-4A99F9D00964}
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
OutputBaseFilename=DrumTerrain-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Drum Terrain.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Drum Terrain was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and press play.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Drum Terrain.vst3"
