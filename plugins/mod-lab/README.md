# Mod Lab

A VST3 / AU modulation effect: chorus, ensemble, flanger, phaser, dimension and disperser in one plug-in. Built with JUCE 8 and CMake.

## Modes

| Mode | What it does |
|---|---|
| Chorus | Two modulated delay taps per side, opposite LFO phases |
| Ensemble | Three voices, each with a slow LFO plus a faster shimmer, for string-machine thickness |
| Flanger | Single short modulated delay with signed feedback (negative = hollow, through-zero feel) |
| Phaser | 2 to 32 all-pass stages swept by the LFO, with feedback |
| Dimension | Static widener: two fixed taps per side with tiny drift and cross-channel subtraction |
| Disperser | Cascade of staggered all-pass filters that smears transients (up to 32 stages) |

## Install (Windows, Ableton Live Standard)

1. Run `ModLab-1.0.0-Setup.exe`. It installs `Mod Lab.vst3` to `C:\Program Files\Common Files\VST3`.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Mod Lab.

macOS (universal VST3 and AU, unsigned) is built by the shared macOS workflow; see `docs/macos.md`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ModLab_VST3
```

Output: `build/ModLab_artefacts/Release/VST3/Mod Lab.vst3`. Installer: compile `installer/ModLab.iss` with Inno Setup.
CI (`.github/workflows/mod-lab.yml`) builds on Windows and Linux and runs pluginval at strictness level 5.

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `mode` | Mode | Chorus, Ensemble, Flanger, Phaser, Dimension, Disperser | Chorus |
| `rate` | Rate | 0.02 to 10 Hz | 0.6 |
| `depth` | Depth | 0 to 1 | 0.5 |
| `mix` | Mix | 0 to 1 | 0.5 |
| `feedback` | Feedback | -0.95 to 0.95 | 0 |
| `delay` | Delay | 0.1 to 30 ms (delay modes) | 12 |
| `freq` | Frequency | 80 to 8000 Hz (Phaser, Disperser) | 800 |
| `stereo` | Stereo | 0 to 1 (LFO phase offset, up to 180 deg) | 0.5 |
| `stages` | Stages | 2 to 32 (Phaser, Disperser) | 6 |
| `tone` | Tone | 0 to 1, low-pass on the wet signal | 0.8 |
| `output` | Output | -24 to +12 dB | 0 |

33 factory presets in six categories; user presets are saved as `.mlpreset` files in `Documents/Mod Lab/Presets`.
