# Underwater

A VST3 effect that makes any sound feel submerged: a slowly drifting, random-walk low-pass, gentle pitch wobble and chorus-like smear, all driven by a single **Depth** macro that also darkens the tone and narrows the stereo image. Built with JUCE 8 and CMake.

Inspired by RC-20 Retro Color's Wobble/Flux modules and Ableton Auto Filter.

## Install (Windows, Ableton Live Standard)

1. Run `Underwater-1.0.0-Setup.exe` (installs `Underwater.vst3` to `C:\Program Files\Common Files\VST3`), or copy the bundle there by hand.
2. In Live: Preferences > Plug-ins > turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Underwater.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Underwater_VST3
```

CI (`.github/workflows/underwater.yml` at the repo root) builds on Windows and Linux and runs pluginval at strictness 5.

## Parameters

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `depth` | Depth | 0–100 % | 60 | Macro: lowers cutoff, deepens motion, narrows stereo |
| `current` | Current | 0.02–6 Hz | 0.3 | Speed of drift and wobble |
| `turbulence` | Turbulence | 0–100 % | 40 | Sine sweep (0) to random walk (100) |
| `wobble` | Wobble | 0–100 % | 40 | Pitch wobble, capped near ±35 cents |
| `resonance` | Resonance | 0–100 % | 25 | Filter Q 0.6–9.6 with level compensation |
| `tone` | Tone | 100 Hz–18 kHz | 3.5 kHz | Base cutoff before Depth |
| `width` | Width | 0–100 % | 80 | Stereo width of the wet signal |
| `mix` | Mix | 0–100 % | 100 | Dry/wet (dry is delay-compensated) |
| `smear` | Smear | 0–100 % | 30 | Second modulated tap for chorus blur |
| `output` | Output | -24 to +12 dB | 0 | |

35 factory presets in 8 categories, plus user presets saved to `Documents/Underwater/Presets`. The plug-in reports 14 ms latency to the host so it stays aligned.
