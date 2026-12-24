; Inno Setup script for Progression Pad (VST3, 64-bit only)
; Build the plugin first (Release), then compile this script with ISCC /DVstSource=<path to "Progression Pad.vst3" folder>.
#define MyAppName "Progression Pad"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "OlAudio"
#ifndef VstSource
#define VstSource "..\build\ProgressionPad_artefacts\Release\VST3\Progression Pad.vst3"
#endif

[Setup]
AppId={{A0A2D9B8-C964-4EBB-82CE-B2F40913A383}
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
OutputBaseFilename=ProgressionPad-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3

[Files]
Source: "{#VstSource}\*"; DestDir: "{commoncf64}\VST3\Progression Pad.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Progression Pad was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), put it on a MIDI track and press play.

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Progression Pad.vst3"
