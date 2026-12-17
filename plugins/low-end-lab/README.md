# Low End Lab

A VST3 / AU low-end toolkit for dance music: bass harmonics, mono-below, techno rumble and a kick/bass tuning check in one plug-in. Built with JUCE 8 and CMake.

## Sections

| Section | What it does |
|---|---|
| Mono below | Linkwitz-Riley 4th-order split. Everything under the crossover (20 to 300 Hz) is summed toward mono; the highs keep their stereo image. |
| Harmonics | Saturates a band built around the bass fundamental (Source) and adds only the new harmonics above it, so the sub keeps its weight while bass and 808s stay audible on small speakers. Even, odd or both; Tone low-passes the result. |
| Techno rumble | Low-passes the incoming kick into a dense four-comb reverb, filters the tail (40 to 250 Hz), and ducks it by the dry signal so the rumble swells back between kicks. Decay 0.3 to 8 s. |
| Tuning check | Tracks the fundamental of the incoming low band (24 to 220 Hz) and shows note, Hz and cents. Pick the track key to see how far the kick is from the root, or press Capture kick while the kick plays alone, then play the bass to get the interval and a retune suggestion. |

## Install (Windows, Ableton Live Standard)

1. Run `LowEndLab-1.0.0-Setup.exe`. It installs `Low End Lab.vst3` to `C:\Program Files\Common Files\VST3`.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Low End Lab.

macOS (universal VST3 and AU, unsigned) is built by the shared macOS workflow; see `docs/macos.md`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target LowEndLab_VST3
```

Output: `build/LowEndLab_artefacts/Release/VST3/Low End Lab.vst3`. Installer: compile `installer/LowEndLab.iss` with Inno Setup.
Engine tests (no JUCE needed): `g++ -std=c++17 -O2 Tests/engine_test.cpp -o engine_test && ./engine_test`.
CI (`.github/workflows/low-end-lab.yml`) runs the engine tests, builds on Windows and Linux and runs pluginval at strictness level 5.

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `monoFreq` | Mono Below | 20 to 300 Hz | 120 |
| `monoAmt` | Mono Amount | 0 to 1 | 1 |
| `harmMix` | Harmonics | 0 to 1 | 0 |
| `harmDrive` | Harmonic Drive | 0 to 1 | 0.5 |
| `harmFreq` | Harmonic Source | 30 to 200 Hz | 80 |
| `harmTone` | Harmonic Tone | 500 to 8000 Hz | 3000 |
| `harmType` | Harmonic Type | Even, Odd, Both | Both |
| `rumbleMix` | Rumble | 0 to 1 | 0 |
| `rumbleDecay` | Rumble Decay | 0.3 to 8 s | 2.5 |
| `rumbleFreq` | Rumble Filter | 40 to 250 Hz | 100 |
| `rumbleDuck` | Rumble Duck | 0 to 1 | 0.6 |
| `key` | Key | Off, C to B | Off |
| `output` | Output | -24 to +12 dB | 0 |

21 factory presets in five categories (the Key setting is left alone when a preset loads); user presets are saved as `.lelpreset` files in `Documents/Low End Lab/Presets`.
