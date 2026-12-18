; Inno Setup script for Break Sampler. Build with: ISCC /DVst3Dir=<path to "Break Sampler.vst3" folder> installer\BreakSampler.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\BreakSampler_artefacts\Release\VST3\Break Sampler.vst3"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{5F1B7C2E-93A4-4D6B-8E0A-2C7D41B9A6E5}
AppName=Break Sampler
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=Break Sampler
DisableProgramGroupPage=yes
OutputBaseFilename=BreakSampler-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\Break Sampler

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Break Sampler.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=Break Sampler was installed to C:\Program Files\Common Files\VST3. Rescan plug-ins in Ableton Live (Preferences > Plug-ins > Rescan), then drop Break Sampler on a MIDI track and load a loop.
