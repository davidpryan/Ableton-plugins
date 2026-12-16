# Vocal Slicer

A VST3 instrument for playable vocal chops, in the spirit of Simpler's Slice mode and Sampler zones. Drop in a vocal, let it find the slices, and play them from the keyboard or play one slice chromatically. Built with JUCE 8 and CMake.

Set up for Ableton Live Standard (which loads third-party plug-ins as instruments only). The **Drag MIDI** button makes a clip of the slices in their original order, to drop on another track.

## Install (Windows, Ableton Live Standard)

1. Run `VocalSlicer-1.0.0-Setup.exe`. It installs `Vocal Slicer.vst3` to `C:\Program Files\Common Files\VST3`. To install by hand, copy the bundle there.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Vocal Slicer. Put it on a MIDI track. It starts with a built-in demo phrase so you hear it straight away.

## Using it

- **Load a sample**: press *Load...* or drop a WAV, AIFF, FLAC, OGG or MP3 on the window. The audio is saved inside your Live set, so projects stay portable. Samples are normalised to about -1 dBFS and limited to 3 minutes.
- **Slicing**: *Transient* follows onsets (the Sensitivity slider finds more or fewer), *Beat* divides into 2 to 64 equal parts, *Manual* keeps your markers. Up to 64 slices.
- **Edit markers** on the waveform: drag a marker to move it, double-click to add one, double-click a marker to remove it, right-click for a menu. Mouse wheel zooms, Shift+wheel scrolls. Per-slice *Start*, *End*, *Fade in* and *Fade out* sit under the waveform.
- **Slice mode** (default): C1 (MIDI note 36) plays slice 1, C#1 plays slice 2, and so on. Playing a slice again cuts its previous playback.
- **Chromatic mode**: the selected slice plays across the keyboard. The **Root Note** key plays it at its original pitch. *Root = slice pitch* detects the slice's pitch and sets the root and fine tune for you.
- **Formant Lock** keeps the voice natural when you change pitch (pitch-synchronous overlap-add on a pitch track made when the sample loads). Turn it off for tape-style varispeed. **Formant** moves the vocal character on its own. Unvoiced material (breaths, "s" sounds) is handled with randomised grains.
- **One-Shot** plays each slice to its end; turn it off for Gate mode, where key release fades the note (Release knob). **Reverse**, **Mono** with **Glide** (legato glide in Chromatic mode), pitch bend (±2 st) and the sustain pedal work as you would expect.
- **Drag MIDI**: drag the button onto a MIDI track to get a clip that triggers the slices in order, with their original timing at the host tempo.
- Presets: 18 factory presets (Chops and Chromatic) plus your own, saved in `Documents/Vocal Slicer/Presets`. Presets hold the sound settings, not the sample.

## Build

Requires CMake 3.22+ and a C++17 compiler (MSVC 2022, GCC or Clang). JUCE is fetched by CMake.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target VocalSlicer_VST3
cmake --build build --config Release --target VocalSlicerEngineTest   # slicing, pitch tracking and voice tests (no JUCE)
```

Output: `build/VocalSlicer_artefacts/Release/VST3/Vocal Slicer.vst3`.
Installer: compile `installer/VocalSlicer.iss` with Inno Setup after building.
CI (`.github/workflows/vocal-slicer.yml`) builds on Windows and Linux, runs the engine tests and pluginval at strictness level 5.

## Code layout

| File | Purpose |
|---|---|
| `Source/Engine/SliceModel.h` | Sample and slice model, transient and beat slicing, pitch tracking (JUCE-free) |
| `Source/Engine/SliceVoice.h` | Voice: ADSR, PSOLA and varispeed playback, reverse, glide (JUCE-free) |
| `Source/Engine/DemoVocal.h` | Built-in synthetic demo phrase |
| `Source/PluginProcessor.*` | Parameters, MIDI, voice allocation, sample and slice editing, state (sample embedded as FLAC), MIDI export |
| `Source/PluginEditor.*` | Waveform editor, controls, keyboard, drag and drop |
| `Source/FactoryPresets.h` | Factory presets |
| `Tests/engine_test.cpp` | Engine tests |

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `mode` | Play Mode | Slice / Chromatic | Slice |
| `root` | Root Note | 0 to 127 | 60 (C3) |
| `tune` / `fine` | Tune / Fine Tune | ±24 st / ±100 ct | 0 |
| `lock` | Formant Lock | on/off | on |
| `formant` | Formant | ±12 st | 0 |
| `attack` `decay` `sustain` `release` | Envelope | 0.5 ms to 5/8 s, 0 to 100 % | 2 ms, 200 ms, 100 %, 50 ms |
| `glide` | Glide (Mono) | 0 to 2000 ms | 0 |
| `mono` `reverse` `oneshot` | Mono, Reverse, One-Shot | on/off | off, off, on |
| `velocity` | Velocity amount | 0 to 100 % | 70 % |
| `gain` | Gain | -24 to +12 dB | 0 |
| `slicemode` `sens` `div` | Slice Mode, Sensitivity, Divisions | Transient/Beat/Manual, 0 to 1, 2 to 64 | Transient, 50 %, 8 |

## Known limits

- Mono or stereo samples only; stereo is analysed as a mono mix. PSOLA follows one pitch track, so polyphonic material (chords, choirs) is better played with Formant Lock off.
- Large pitch shifts (more than about an octave down) on unvoiced material sound granular.
