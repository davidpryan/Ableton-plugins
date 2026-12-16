# Underwater

A VST3 effect that makes any sound feel submerged: a slowly drifting, random-walk low-pass, gentle pitch wobble and chorus-like smear, all driven by a single **Depth** macro that also darkens the tone and narrows the stereo image. Built with JUCE 8 and CMake.

**v1.1 adds two modes** (pick with the Mode box): **Slowed + Reverb** (real-time varispeed pitch drop from 1.0x down to 0.5x, then a large damped reverb) and **Witch-House Fog** (darker, longer, grittier tails with saturation). **Classic** is the original effect and is the default, so existing projects sound unchanged.

Inspired by RC-20 Retro Color's Wobble/Flux modules and Ableton Auto Filter.

## Install (Windows, Ableton Live Standard)

1. Run `Underwater-1.1.0-Setup.exe` (installs `Underwater.vst3` to `C:\Program Files\Common Files\VST3`), or copy the bundle there by hand.
2. In Live: Preferences > Plug-ins > turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Underwater.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Underwater_VST3
```

CI (`.github/workflows/underwater.yml` at the repo root, path-filtered) runs the JUCE-free engine test, builds on Windows and Linux with pluginval at strictness 5, and builds an unsigned universal (arm64 + x86_64) macOS VST3 + AU with a `.pkg` installer (right-click > Open on first run).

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
| `mode` | Mode | Classic / Slowed + Reverb / Witch-House Fog | Classic | Selects the signal path |
| `speed` | Speed | 0.5x–1.0x | 0.85x | Varispeed ratio (pitch drops by the same ratio, shown in semitones); slow drift via Wobble |
| `space` | Space | 0–100 % | 50 | Reverb amount (new modes) |
| `decay` | Decay | 1–20 s | ~4.5 s | Reverb RT60; Fog stretches it 1.5x |
| `grit` | Grit | 0–100 % | 30 | Saturation into the reverb send |

In the new modes Tone sets the reverb damping. Varispeed is real time, so it lowers pitch (like a slowed record) without lengthening the audio; the wet path adds ~45 ms of extra delay on top of the reported 14 ms, so use Mix at 100 % for the intended sound.

59 factory presets in 10 categories (24 new: 12 Slowed + Reverb, 12 Witch-House Fog), plus user presets saved to `Documents/Underwater/Presets`. The plug-in reports 14 ms latency to the host so it stays aligned.
