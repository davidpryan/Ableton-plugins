# Chord Engine

Chord memory, chord-to-key player, arpeggiator and chord grooves in one VST3 for Ableton Live Standard (Windows).

Live Standard cannot host third-party MIDI effects, so Chord Engine is an **instrument with MIDI output** plus a **Drag MIDI** export.

## Features
- **Play**: scale-aware chord keys (diatonic + borrowed chords on black keys), 32 chord types, inversions, spread, bass modes, voice leading, hold/latch, strum, scale lock, pass-through, keyswitches, chord display and key detection.
- **Chord Map**: assign any chord to any key (learn from MIDI, copy/paste, 13 chord sets, import MIDI), stored relative to the trigger key.
- **Arp**: 13 patterns, 16-step lanes (octave, chord note, velocity, gate), swing, host sync.
- **Groove**: 16 rhythm presets with per-step velocity and length, randomize.
- **Progression**: 8-slot progression, genre generator with complexity and locks, next-chord ideas, circle of fifths, follow transport or play from keys, Drag MIDI export.
- ~95 factory presets, user presets, A/B compare, undo/redo, built-in preview synth.

## Ableton Live setup
1. Put Chord Engine on a MIDI track (as an instrument).
2. On another MIDI track, set **MIDI From** to the Chord Engine track and choose *Chord Engine* as the source, then add your instrument there.
3. Or drag the generated clip from **Drag MIDI** straight onto any MIDI track.

## Build
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Engine unit tests only: `-DCE_BUILD_TESTS=ON -DCE_TESTS_ONLY=ON`, then `ctest`.
CI (`.github/workflows/chord-engine.yml`) builds on Windows, runs pluginval (strictness 5) and builds the installer.
