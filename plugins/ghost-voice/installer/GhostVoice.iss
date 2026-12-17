; ---------------------------------------------------------------------------
; Ghost Voice - Inno Setup 6 installer script (Windows x64 only)
;
; Requires the Release build first (scripts\build-windows.ps1 or CI).
; Compile from plugins\ghost-voice with:
;     iscc installer\GhostVoice.iss
; Output: installer\Output\GhostVoice-1.0.0-Setup.exe
;
; Source paths are relative to this .iss file, so the script works from any
; working directory.
; ---------------------------------------------------------------------------

#define MyAppName      "Ghost Voice"
#define MyAppVersion   "1.1.0"
#define MyAppPublisher "OlAudio"
#define MyAppURL       "https://github.com/davidpryan/Ableton-plugins"
#define MyBundleName   "Ghost Voice.vst3"

[Setup]
; AppId identifies the product for upgrades and uninstall. Keep it the same in every release.
AppId={{A659C0CF-BCF9-4C11-91FA-075857B8511C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppCopyright=Copyright (C) OlAudio

; {app} holds the factory docs. The VST3 bundle goes to the system VST3 folder (see [Files]).
DefaultDirName={autopf64}\OlAudio\{#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=yes

; Writing to Common Files\VST3 needs administrator rights.
PrivilegesRequired=admin

; x64 only: install in 64-bit mode and refuse 32-bit Windows.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

; Output
OutputDir=Output
OutputBaseFilename=GhostVoice-{#MyAppVersion}-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

; Uninstall support: Inno writes unins000.exe and an Apps & Features entry.
; The uninstaller removes every file this installer placed.
Uninstallable=yes
UninstallDisplayName={#MyAppName} {#MyAppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; The VST3 bundle is a folder, so copy the whole tree with recursesubdirs and createallsubdirs.
; Destination resolves to C:\Program Files\Common Files\VST3\Ghost Voice.vst3 on 64-bit Windows.
Source: "..\build\GhostVoice_artefacts\Release\VST3\{#MyBundleName}\*"; DestDir: "{commoncf64}\VST3\{#MyBundleName}"; Flags: ignoreversion recursesubdirs createallsubdirs

; Factory docs go to the application folder. skipifsourcedoesntexist lets the build
; succeed while the docs folder is still empty.
Source: "..\docs\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist

[Icons]
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
