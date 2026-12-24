; Inno Setup script for Riff Mutator (VST3, 64-bit only)
; Build the plug-in first (Release), then compile with ISCC /DVstSource=<path to "Riff Mutator.vst3" folder>.
#define MyAppName "Riff Mutator"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\RiffMutator_artefacts\Release\VST3\Riff Mutator.vst3"
#endif

[Setup]
AppId={{85BC18F4-DBCC-48C6-92AA-EFEC87788013}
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
OutputBaseFilename=RiffMutator-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Riff Mutator.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Riff Mutator was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and press play.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Riff Mutator.vst3"
