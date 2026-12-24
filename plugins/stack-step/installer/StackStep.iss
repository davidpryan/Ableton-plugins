; Inno Setup script for Stack Step (VST3, 64-bit only)
; Build the plug-in first (Release), then compile with ISCC /DVstSource=<path to "Stack Step.vst3" folder>.
#define MyAppName "Stack Step"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\StackStep_artefacts\Release\VST3\Stack Step.vst3"
#endif

[Setup]
AppId={{7D1F4A2C-9B36-4E0D-8A57-3C6E1B90F5D2}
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
OutputBaseFilename=StackStep-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Stack Step.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Stack Step was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and press play.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Stack Step.vst3"
