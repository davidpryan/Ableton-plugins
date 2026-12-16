# Ghost Voice

A real-time vocal pitch, formant and robot transformer for Ableton Live (VST3 on Windows x64; unsigned universal VST3 + AU on macOS).
It covers the ground of Little AlterBoy-style voice shifting, VT-4-style robot and harmony, and
Manipulator-style character warping and A/B morphing, with its own engine, look and presets.

![Ghost Voice editor](docs/screenshot.png)

## Features

| Area | What you get |
|---|---|
| Pitch | ±24 semitones, snap to semitones or continuous |
| Formant | ±12 semitones, independent of pitch; **Link** makes formant follow pitch like a tape-speed change |
| Modes | **Transpose**, **Quantize** (snap to Key + Scale with Retune speed, 11 scales), **Robot** (monotone at a chosen note, with Glide), **MIDI** (play the voice from a keyboard; extra held notes become harmonies; Latch, Glide, pitch bend ±2 st) |
| Layers | Octave Down and Octave Up voices, two diatonic Harmony voices (scale steps, or semitones in Chromatic), Humanize drift, stereo Width |
| Character | **Alpha** (non-linear vocal-tract warp), **Bend** (inharmonic metallic dispersion), **Harmonics** (odd/hollow to even/bright) |
| Freeze | Captures and loops the last 1/32 to 1 bar of voice (host-tempo synced), from smooth drones to stutter chops |
| Output | Drive (anti-aliased saturation), Low Cut, High Cut, Reverb with Size, Mix, Output |
| Harmonizer (wave 2) | **Harmonizer** mode: the lead snaps to Key + Scale and the two harmony voices follow a **Chord** (Triad Up/Down, Open Triad, Fifths, Sixths, Octaves, Sixth Stack), with **Harmony Formant** for a mixed choir |
| Hyper chain (wave 2) | The hyperpop finish: **Crush** (sample-rate and bit reduction), **Shine** (saturated top-end exciter), **Smash** (hard clip), a **Hyper** master amount (0 = bit-exact bypass) and **Hard Tune** (zero retune time) |
| Riser (wave 2) | **RISE** sweeps pitch by Depth over 1 beat to 8 bars (host tempo) with a Curve, while **Swell** opens reverb, drive, hyper and the harmonies; switching off drops back in 80 ms |
| Workflow | 96 factory presets in 12 banks (new: Hyperpop, Risers, Harmonizer), user presets as files, A/B compare, Morph between A and B, undo/redo, resizable UI (70–200%), help text on every control |
| Tracking | Range (Low / Mid / High / Wide) and Sensitivity; breaths and consonants pass through unshifted so they stay natural |

Latency is fixed at 44 ms at every sample rate and reported to Live, so delay compensation keeps it in time.

## Using it in Live

1. Install (below), then in Live turn on **Preferences > Plug-ins > Use VST3 Plug-in System Folders** and press **Rescan**.
2. Drop **Ghost Voice** on a vocal audio track. Pick a preset from the bar at the top.
3. **MIDI mode:** create a MIDI track, set its **MIDI To** to the vocal track and choose *Ghost Voice* in the lower chooser. Arm or set Monitor to *In* and play notes. The sung voice follows the lead note, and up to two more held notes sound on the harmony voices.
4. **Freeze** is a performance control: map it to a pad or automate it for chops. Freeze Length follows the Live tempo.

The first 8 parameters (Pitch, Formant, Mix, Mode, Drive, Octave Down, Octave Up, Freeze) are the ones Push and Live's Configure mode show first.

## Building

Requirements: Visual Studio 2022 or newer (Desktop C++ workload) and CMake 3.22+. JUCE 8 is downloaded by CMake.

```powershell
cd plugins\ghost-voice
scripts\build-windows.bat              # or: powershell -File scripts\build-windows.ps1 -Install -Pluginval
```

The plug-in lands in `build\GhostVoice_artefacts\Release\VST3\Ghost Voice.vst3`. `-Install` copies it to
`C:\Program Files\Common Files\VST3` (run as administrator). `installer\GhostVoice.iss` builds an Inno Setup installer.
CI (`.github/workflows/ghost-voice.yml`) builds on Windows, runs the DSP tests and pluginval at strictness 10, and uploads the
VST3 and the installer as artifacts.

DSP tests only (any OS, no JUCE): `cmake -S . -B build -DGV_BUILD_PLUGIN=OFF && cmake --build build && ctest --test-dir build`.
Pass `--wav-dir DIR` to `GhostVoiceTests` to write the rendered test audio.

## How it works

- **Pitch tracking:** YIN computed with an FFT every 4 ms, with pYIN-style candidate tracking to avoid octave jumps and hysteresis on the voiced/unvoiced decision (`Source/dsp/PitchTracker.*`).
- **Shifting:** TD-PSOLA. Analysis marks sit on glottal peaks; five synthesis voices (lead, two octaves, two harmonies) re-space the grains at the target period. Each grain is time-warped by the formant ratio (and the Alpha curve) before overlap-add, so formants move independently of pitch. At 0 st the wet signal is phase-locked to the dry signal, so parallel blends do not comb-filter (`Source/dsp/GhostVoiceEngine.cpp`).
- **Harmonics** add a second copy of each grain half a period later (inverted for odd-only, upright for even-only). **Bend** is a 16-stage dispersive all-pass. **Freeze** copies the recent audio and its pitch marks and loops through them.

The DSP core is plain C++17 with no JUCE dependency, so `tests/EngineTests.cpp` checks it offline: pitch accuracy across ±19 st, formant independence, Robot, Quantize, MIDI, layers and panning, breath pass-through, silence, extreme input, block-size independence, latency alignment, Freeze, Character controls, a sung phrase with breaths, and CPU, at 44.1, 48 and 96 kHz.

## Source layout

```
Source/Parameters.*        parameter IDs, ranges, defaults (never rename IDs after release)
Source/PluginProcessor.*   host glue, MIDI, A/B snapshots and morph, state
Source/PresetManager.*     factory + user presets (Documents/OlAudio/Ghost Voice/Presets/*.gvpreset)
Source/FactoryPresets.h    the factory bank
Source/PluginEditor.*, Source/ui/*   editor, look-and-feel, widgets
Source/HelpText.cpp        help text for every control
Source/dsp/*               the engine (no JUCE)
tests/EngineTests.cpp      offline DSP tests
```
