# Tuning Lab

A VST3 / AU instrument that retunes any MIDI synth to microtonal scales and maqam tunings. Played notes are mapped to a scale, then sent out as **MPE**: every note gets its own MIDI channel (2-16) with a pitch bend that lands it on the exact pitch. It also has a built-in preview tone at the exact tuned pitch, so you can hear a scale straight away. Built with JUCE 8 and CMake.

## What it does

- **32 built-in tunings**: 12-TET, just intonation, Pythagorean, meantone, Werckmeister and Kirnberger temperaments; 17, 19, 22, 24, 31, 34, 41 and 53-EDO and Bohlen-Pierce; nine Arabic maqamat (Rast, Bayati, Hijaz, Saba, Sikah, Nahawand, Kurd, Ajam, Nawa Athar) in quarter tones; just-intonation ragas; gamelan and harmonic-series scales.
- **Scala import**: load any `.scl` file. The custom scale is saved inside the project and in user presets.
- **Tonic, A4 reference (415-466 Hz) and fine tune** for the whole tuning.
- **Key mapping**: *Snap* keeps a normal 12-key layout and plays the nearest scale degree (maqam and raga on a plain keyboard). *Linear* makes every key the next scale degree (19, 24, 31, 53-EDO and other big scales). *Auto* picks per scale.
- **MPE output**: lower zone, 15 member channels, configurable per-note bend range (2, 12, 24, 48, 96 semitones; 48 is the MPE default). The MPE zone and bend range are sent on load. The controller's pitch wheel (+/-2 semitones), sustain pedal, mod wheel, channel pressure and polyphonic aftertouch are forwarded.
- Pitch ruler showing the scale degrees against the 12-TET grid, and a readout of the Hz and cents offset of the note you just played.

## Using it in Ableton Live

Live does not let a VST3 pass MIDI on to other devices, so in Live use Tuning Lab on its own as an instrument with the built-in preview tone, or load it in a DAW or host that routes plug-in MIDI output to another instrument (Reaper, Bitwig, Cubase, Studio One, or a standalone MIDI loopback). For a downstream synth, enable MPE mode on it, set its per-note bend range to match **MPE Bend Range**, and turn **Preview Synth** off if you do not want the built-in tone.

## Install (Windows)

1. Run `TuningLab-1.0.0-Setup.exe`. It installs `Tuning Lab.vst3` to `C:\Program Files\Common Files\VST3`.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Tuning Lab.

macOS (universal VST3 and AU, unsigned) is built by the shared macOS workflow; see `docs/macos.md`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TuningLab_VST3
```

The scale, mapping, Scala parser and MPE allocator live in `Source/TuningEngine.h` with no JUCE dependency. Run the tests with:

```
g++ -std=c++17 -ISource Tests/engine_test.cpp -o engine_test && ./engine_test
```
