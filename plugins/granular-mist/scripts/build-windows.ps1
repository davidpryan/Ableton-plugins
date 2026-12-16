<#
.SYNOPSIS
    Builds Granular Mist for Windows x64: VST3, Standalone and the DSP test harness.

.DESCRIPTION
    Steps:
      1. Checks for Visual Studio 2022 or later (located with vswhere) and CMake
         (PATH first, then the copy bundled with Visual Studio).
      2. Configures the CMake project with the newest Visual Studio generator, -A x64.
      3. Builds Release of GranularMist_VST3, GranularMist_Standalone and mist_engine_test.
      4. Runs mist_engine_test.exe.
      5. Prints the path of the built .vst3 bundle.

    Optional:
      -Install    Copies the .vst3 bundle to "C:\Program Files\Common Files\VST3".
                  Requires an elevated (Administrator) PowerShell.
      -Pluginval  Downloads pluginval (Windows) and validates the built .vst3
                  at strictness level 5.

.PARAMETER Install
    Copy the built bundle into the system VST3 folder. Needs Administrator rights.

.PARAMETER Pluginval
    Download pluginval and validate the built plug-in at strictness level 5.

.PARAMETER JuceDir
    Optional path to a local JUCE checkout, passed to CMake as JUCE_DIR.
    If omitted, CMake downloads JUCE 8.0.15 with FetchContent.

.EXAMPLE
    .\build-windows.ps1

.EXAMPLE
    .\build-windows.ps1 -Pluginval
    Build, run tests and validate with pluginval.

.EXAMPLE
    .\build-windows.ps1 -Install
    Run from an elevated PowerShell to install the bundle system-wide.
#>
[CmdletBinding()]
param(
    [switch]$Install,
    [switch]$Pluginval,
    [string]$JuceDir = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

# ---------------------------------------------------------------- constants
$PluginRoot  = Split-Path -Parent $PSScriptRoot                 # ...\plugins\granular-mist
$RepoRoot    = Split-Path -Parent (Split-Path -Parent $PluginRoot)
$BuildDir    = Join-Path $RepoRoot 'build-gm'   # same folder as CI and installer\GranularMist.iss
$Generator   = 'newest Visual Studio'
$BundleName  = 'Granular Mist.vst3'
$BundlePath  = Join-Path $BuildDir "GranularMist_artefacts\Release\VST3\$BundleName"
$StandalonePath = Join-Path $BuildDir 'GranularMist_artefacts\Release\Standalone\Granular Mist.exe'
$SystemVst3  = Join-Path $env:CommonProgramFiles 'VST3'          # C:\Program Files\Common Files\VST3
$PluginvalUrl = 'https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_Windows.zip'

# ---------------------------------------------------------------- helpers
function Write-Step {
    param([string]$Message)
    Write-Host ''
    Write-Host "==> $Message" -ForegroundColor Cyan
}

function Fail {
    # Prints an error and exits with code 1 (exit inside a function ends the script).
    param([string]$Message)
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}

function Invoke-Native {
    # Runs an external program and stops the script if it returns a non-zero exit code.
    # (PowerShell does not do this on its own for native commands.)
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) {
        Fail "'$Exe $($Arguments -join ' ')' failed with exit code $LASTEXITCODE."
    }
}

function Test-IsAdmin {
    $identity  = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Find-VisualStudio2022 {
    # vswhere ships with the VS installer at a fixed location since VS 2017.
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return $null }

    # Newest Visual Studio 2022 or later (version 17+) that has the x64 C++ toolchain.
    # -products * also matches Build Tools 2022, not only the full IDE.
    $path = & $vswhere -latest -products '*' `
        -version '[17.0,)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($path)) { return $null }
    return ([string]($path | Select-Object -First 1)).Trim()
}

function Find-CMake {
    param([string]$VsPath)
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    # Fall back to the CMake that the "C++ CMake tools for Windows" VS component installs.
    if ($VsPath) {
        $bundled = Join-Path $VsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
        if (Test-Path -LiteralPath $bundled) { return $bundled }
    }
    return $null
}

function Invoke-Pluginval {
    param([string]$Vst3)

    Write-Step 'Validating with pluginval (strictness level 5)'

    # Each run gets its own temp folder. The downloaded archive is only extracted
    # there; the executable is run from that folder and removed afterwards.
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ('pluginval-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        $zip     = Join-Path $tmp 'pluginval_Windows.zip'
        $extract = Join-Path $tmp 'bin'

        # Windows PowerShell 5.1 defaults to older TLS; GitHub requires TLS 1.2.
        [Net.ServicePointManager]::SecurityProtocol =
            [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

        Write-Host "Downloading $PluginvalUrl"
        Invoke-WebRequest -Uri $PluginvalUrl -OutFile $zip -UseBasicParsing
        Expand-Archive -LiteralPath $zip -DestinationPath $extract -Force

        $exe = Get-ChildItem -LiteralPath $extract -Filter 'pluginval.exe' -Recurse |
               Select-Object -First 1
        if (-not $exe) { Fail "pluginval.exe was not found in the downloaded archive." }

        # pluginval.exe is a GUI-subsystem app, so a plain call would not wait for it.
        $p = Start-Process -FilePath $exe.FullName -NoNewWindow -Wait -PassThru -ArgumentList @(
            '--strictness-level', '5', '--validate-in-process', '--timeout-ms', '600000',
            '--validate', "`"$Vst3`"")
        if ($p.ExitCode -ne 0) { Fail "pluginval failed with exit code $($p.ExitCode)." }
        Write-Host 'pluginval: validation passed.' -ForegroundColor Green
    }
    finally {
        Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
    }
}

# ---------------------------------------------------------------- prerequisites
Write-Step 'Checking prerequisites'

# Check admin rights up front so -Install does not fail after a long build.
if ($Install -and -not (Test-IsAdmin)) {
    Fail @"
-Install copies the plug-in into '$SystemVst3', which is under Program Files and needs Administrator rights.
Open PowerShell with "Run as administrator" and run this script again with -Install.
(Running without -Install does not need admin rights.)
"@
}

$vsPath = Find-VisualStudio2022
if (-not $vsPath) {
    Fail @"
Visual Studio 2022 or later with the C++ toolchain was not found (checked with vswhere).
Install Visual Studio 2022 or Build Tools for Visual Studio 2022, with the
'Desktop development with C++' workload: https://visualstudio.microsoft.com/downloads/
"@
}
Write-Host "Visual Studio: $vsPath"

$cmake = Find-CMake -VsPath $vsPath
if (-not $cmake) {
    Fail "CMake was not found. Install it from https://cmake.org/download/ and add it to PATH, or add the 'C++ CMake tools for Windows' component in the Visual Studio installer."
}
Write-Host "CMake: $cmake"

# No -G: CMake picks the newest installed Visual Studio generator (2022, 2026, ...)
$cmakeConfigureArgs = @('-S', $PluginRoot, '-B', $BuildDir, '-A', 'x64', '-DMIST_BUILD_TESTS=ON')
if ($JuceDir) {
    if (-not (Test-Path -LiteralPath $JuceDir)) { Fail "JuceDir does not exist: $JuceDir" }
    $cmakeConfigureArgs += "-DJUCE_DIR=$((Resolve-Path -LiteralPath $JuceDir).Path)"
}

# ---------------------------------------------------------------- configure
Write-Step "Configuring ($Generator, x64) in $BuildDir"
Invoke-Native $cmake $cmakeConfigureArgs

# ---------------------------------------------------------------- build
Write-Step 'Building Release: GranularMist_VST3, GranularMist_Standalone, mist_engine_test'
Invoke-Native $cmake @(
    '--build', $BuildDir,
    '--config', 'Release',
    '--target', 'GranularMist_VST3', 'GranularMist_Standalone', 'mist_engine_test',
    '--parallel'
)

# ---------------------------------------------------------------- tests
Write-Step 'Running DSP tests (mist_engine_test)'
$testExe = Get-ChildItem -LiteralPath $BuildDir -Filter 'mist_engine_test.exe' -Recurse | Select-Object -First 1
if (-not $testExe) { Fail 'mist_engine_test.exe was not found in the build folder.' }
Invoke-Native $testExe.FullName @()

# ---------------------------------------------------------------- locate artefacts
Write-Step 'Locating build artefacts'
if (-not (Test-Path -LiteralPath $BundlePath)) {
    Fail "Expected VST3 bundle not found: $BundlePath"
}
$BundlePath = (Resolve-Path -LiteralPath $BundlePath).Path
Write-Host "VST3 bundle: $BundlePath" -ForegroundColor Green
if (Test-Path -LiteralPath $StandalonePath) {
    Write-Host "Standalone:  $StandalonePath" -ForegroundColor Green
}

# ---------------------------------------------------------------- pluginval (optional)
if ($Pluginval) {
    Invoke-Pluginval -Vst3 $BundlePath
}

# ---------------------------------------------------------------- install (optional)
if ($Install) {
    Write-Step "Installing to $SystemVst3"
    New-Item -ItemType Directory -Force -Path $SystemVst3 | Out-Null
    $dest = Join-Path $SystemVst3 $BundleName
    # Remove any previous copy first. Copy-Item -Recurse into an existing folder would nest the bundle.
    if (Test-Path -LiteralPath $dest) {
        Remove-Item -LiteralPath $dest -Recurse -Force
    }
    Copy-Item -LiteralPath $BundlePath -Destination $dest -Recurse -Force
    Write-Host "Installed: $dest" -ForegroundColor Green
}

# ---------------------------------------------------------------- done
Write-Step 'Done'
Write-Host "Built VST3: $BundlePath" -ForegroundColor Green
exit 0
