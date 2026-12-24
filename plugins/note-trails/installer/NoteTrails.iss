; Inno Setup script for Note Trails (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC /DVstSource=<path to "Note Trails.vst3" folder>.
#define MyAppName "Note Trails"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\NoteTrails_artefacts\Release\VST3\Note Trails.vst3"
#endif

[Setup]
AppId={{C7FC6728-A9B6-4F04-A0BF-DA3CDE6F5FA6}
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
OutputBaseFilename=NoteTrails-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Note Trails.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Note Trails was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and play a note.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Note Trails.vst3"
