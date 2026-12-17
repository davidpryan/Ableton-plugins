; ---------------------------------------------------------------------------
; Vocal Suite - Inno Setup 6 installer script (Windows x64 only)
;
; Requires the Release build first (scripts\build-windows.ps1 or CI).
; Compile from plugins\vocal-suite with:
;     iscc installer\VocalSuite.iss
; Output: installer\Output\VocalSuite-1.1.0-Setup.exe
;
; Source paths are relative to this .iss file, so the script works from any
; working directory.
; ---------------------------------------------------------------------------

#define MyAppName      "Vocal Suite"
#define MyAppVersion   "1.1.0"
#define MyAppPublisher "OlAudio"
#define MyAppURL       "https://github.com/davidpryan/Ableton-plugins"
#define MyBundleName   "Vocal Suite.vst3"

[Setup]
; AppId identifies the product for upgrades and uninstall. Keep it the same in every release.
AppId={{5D2E7A41-93B6-4C0F-8E21-7B1D4F6A9C38}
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
OutputBaseFilename=VocalSuite-{#MyAppVersion}-Setup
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
; Destination resolves to C:\Program Files\Common Files\VST3\Vocal Suite.vst3 on 64-bit Windows.
Source: "..\build\VocalSuite_artefacts\Release\VST3\{#MyBundleName}\*"; DestDir: "{commoncf64}\VST3\{#MyBundleName}"; Flags: ignoreversion recursesubdirs createallsubdirs

; Factory docs go to the application folder. skipifsourcedoesntexist lets the build
; succeed while the docs folder is still empty.
Source: "..\docs\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist

[Icons]
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
