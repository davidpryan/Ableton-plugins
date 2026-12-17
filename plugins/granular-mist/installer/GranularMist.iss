; ---------------------------------------------------------------------------
; Granular Mist - Inno Setup 6 installer script (Windows x64 only)
;
; Requires the Release build first (scripts\build-windows.ps1 or CI).
; Compile from plugins\granular-mist with:
;     iscc installer\GranularMist.iss
; Output: installer\Output\GranularMist-1.1.0-Setup.exe
;
; Source paths are relative to this .iss file. BuildDir defaults to the folder the
; build script and CI use (build-gm at the repository root); override with
;     iscc /DBuildDir=C:\path\to\build installer\GranularMist.iss
; ---------------------------------------------------------------------------

#define MyAppName      "Granular Mist"
#define MyAppVersion   "1.1.0"
#define MyAppPublisher "OlAudio"
#define MyAppURL       "https://github.com/davidpryan/Ableton-plugins"
#define MyBundleName   "Granular Mist.vst3"

#ifndef BuildDir
  #define BuildDir "..\..\..\build-gm"
#endif

[Setup]
; AppId identifies the product for upgrades and uninstall. Keep it the same in every release.
AppId={{37C9B4F2-AFB4-4C10-AE95-34D9873E22FD}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppCopyright=Copyright (C) OlAudio

; {app} holds the readme. The VST3 bundle goes to the system VST3 folder (see [Files]).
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
OutputBaseFilename=GranularMist-{#MyAppVersion}-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

; Uninstall support: Inno writes unins000.exe and an Apps & Features entry.
; The uninstaller removes every file this installer placed (user presets in Documents are left alone).
Uninstallable=yes
UninstallDisplayName={#MyAppName} {#MyAppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; The VST3 bundle is a folder, so copy the whole tree with recursesubdirs and createallsubdirs.
; Destination resolves to C:\Program Files\Common Files\VST3\Granular Mist.vst3 on 64-bit Windows.
Source: "{#BuildDir}\GranularMist_artefacts\Release\VST3\{#MyBundleName}\*"; DestDir: "{commoncf64}\VST3\{#MyBundleName}"; Flags: ignoreversion recursesubdirs createallsubdirs

Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
