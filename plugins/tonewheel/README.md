# Tonewheel

A VST3 / AU drawbar organ with a rotary speaker, built with JUCE 8 and CMake. Plays 128-note polyphony from MIDI.

## What it models

| Section | What it does |
|---|---|
| Drawbars | Nine harmonic drawbars (16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'), each 0 to 8 in 3 dB steps, with bass and treble foldback like a real tone generator |
| Percussion | 2nd or 3rd harmonic, fast or slow decay, normal or soft. Single-triggered (only the first key of a legato phrase) and mutes the 1' drawbar |
| Key click | Short contact click at note-on |
| Vibrato / chorus | Scanner vibrato V1-V3 and chorus C1-C3 |
| Drive | Tube-style preamp overdrive ahead of the speaker |
| Rotary | Crossover at 800 Hz into a treble horn and a bass drum. Each rotor has its own speed, gradual ramp up and down, Doppler delay and amplitude modulation, picked up by two virtual mics (Mic Width) |

The organ is not velocity sensitive, as on the real thing. With Rotary Speed on Slow, the mod wheel (CC1) switches to Fast, like the Leslie switch.

## Install (Windows, Ableton Live Standard)

1. Run `Tonewheel-1.0.0-Setup.exe`. It installs `Tonewheel.vst3` to `C:\Program Files\Common Files\VST3`.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Tonewheel and put it on a MIDI track.

macOS (universal VST3 and AU, unsigned) is built by the shared macOS workflow; see `docs/macos.md`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Tonewheel_VST3
```

Output: `build/Tonewheel_artefacts/Release/VST3/Tonewheel.vst3`. Installer: compile `installer/Tonewheel.iss` with Inno Setup.
Engine tests (no JUCE needed): `cmake -S . -B build-tests -DTONEWHEEL_BUILD_TESTS=ON -DTONEWHEEL_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
CI (`.github/workflows/tonewheel.yml`) runs the engine tests, builds on Windows and Linux, and runs pluginval at strictness level 5.

## Parameters

Drawbars `draw1` to `draw9` (0-8), `perc` (Off/2nd/3rd), `percDecay`, `percVol`, `vib` (Off, V1-V3, C1-C3), `rotary`, `speed` (Stop/Slow/Fast), `click`, `drive`, `horn`, `drum`, `width`, `rotMix`, `output`. The drawbars and percussion come first so they land on Live's first Configure slots. 22 factory presets plus user presets saved to `Documents/Tonewheel/Presets`.
