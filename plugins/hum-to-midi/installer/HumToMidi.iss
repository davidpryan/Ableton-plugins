; Inno Setup script for Hum to MIDI.
; Build with: ISCC /DVst3Dir=<path to "Hum to MIDI.vst3"> /DStandaloneExe=<path to "Hum to MIDI.exe"> installer\HumToMidi.iss
#ifndef Vst3Dir
  #define Vst3Dir "..\build\HumToMidi_artefacts\Release\VST3\Hum to MIDI.vst3"
#endif
#ifndef StandaloneExe
  #define StandaloneExe "..\build\HumToMidi_artefacts\Release\Standalone\Hum to MIDI.exe"
#endif
#define AppVersion "1.0.0"

[Setup]
AppId={{B3E1C7A4-6F25-4D8B-9A10-2C47E5D9F361}
AppName=Hum to MIDI
AppVersion={#AppVersion}
AppPublisher=OlAudio
DefaultDirName={autopf}\OlAudio\Hum to MIDI
DisableDirPage=yes
DefaultGroupName=Hum to MIDI
DisableProgramGroupPage=yes
OutputBaseFilename=HumToMidi-{#AppVersion}-Setup
OutputDir=Output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Hum to MIDI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StandaloneExe}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Hum to MIDI"; Filename: "{app}\Hum to MIDI.exe"

[Messages]
FinishedLabel=Hum to MIDI was installed. The VST3 is in C:\Program Files\Common Files\VST3: rescan plug-ins in Live (Preferences > Plug-ins > Rescan), put it on an audio track with your mic, then on a MIDI track set MIDI From to that track and choose "Hum to MIDI". The standalone app is in the Start menu.
