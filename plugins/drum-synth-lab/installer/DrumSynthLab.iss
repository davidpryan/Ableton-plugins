; Inno Setup script for Drum Synth Lab. Build with: ISCC /DVst3Dir=<path to "Drum Synth Lab.vst3" folder> installer\DrumSynthLab.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\DrumSynthLab_artefacts\Release\VST3\Drum Synth Lab.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5D48B1AC-B803-468E-A919-6EE41D5190E0}
AppName=Drum Synth Lab
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Drum Synth Lab
DisableProgramGroupPage=yes
OutputBaseFilename=DrumSynthLab-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Drum Synth Lab

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Drum Synth Lab.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Drum Synth Lab was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Drum Synth Lab on a MIDI track.
