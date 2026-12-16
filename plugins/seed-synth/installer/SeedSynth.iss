; Inno Setup script for Seed Synth. Build with: ISCC /DVst3Dir=<path to "Seed Synth.vst3" folder> installer\SeedSynth.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\SeedSynth_artefacts\Release\VST3\Seed Synth.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{7B1E2C4D-5A6F-4E8B-9C3D-2F1A0B9E8D71}
AppName=Seed Synth
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Seed Synth
DisableProgramGroupPage=yes
OutputBaseFilename=SeedSynth-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Seed Synth

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Seed Synth.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Seed Synth was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Seed Synth on a MIDI track.
