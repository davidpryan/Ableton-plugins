# Chord Engine

Chord memory, chord-to-key player, arpeggiator and chord grooves in one VST3 for Ableton Live Standard (Windows).

Live Standard cannot host third-party MIDI effects, so Chord Engine is an **instrument with MIDI output** plus a **Drag MIDI** export.

## Features
- **Play**: scale-aware chord keys (diatonic + borrowed chords on black keys), 32 chord types, inversions, spread, bass modes, voice leading, hold/latch, strum, scale lock, pass-through, keyswitches, chord display and key detection.
- **Chord Map**: assign any chord to any key (learn from MIDI, copy/paste, 13 chord sets, import MIDI), stored relative to the trigger key.
- **Arp**: 13 patterns, 16-step lanes (octave, chord note, velocity, gate), swing, host sync.
- **Groove**: 16 rhythm presets with per-step velocity and length, randomize.
- **Progression**: 8-slot progression, genre generator with complexity and locks, next-chord ideas, circle of fifths, follow transport or play from keys, Drag MIDI export.
- **Voicing** (1.1): a voice-leading view of the progression (every voice drawn as a line between chords, with total movement, held notes and parallel 5th / octave warnings), **reharmonization** (per-chord substitutions: tritone sub, relative/mediant/parallel minor, secondary dominant, tritone approach, passing diminished, backdoor, colour chords; or Subtle / Medium / Wild on the whole progression, undoable, locked chords kept), and two voicing modes:
  - **Gospel**: left hand root + 5th, right hand a close 3rd / 7th / 9th / 13th cluster (minor chords get 9ths and 11ths, dominants 9ths and 13ths).
  - **Future bass**: sub + root, then a wide 5th / 7th / 9th / 3rd stack across three octaves for supersaw pads.
- ~108 factory presets (13 new Gospel and Future Bass presets), user presets, A/B compare, undo/redo, built-in preview synth.

## Ableton Live setup
1. Put Chord Engine on a MIDI track (as an instrument).
2. On another MIDI track, set **MIDI From** to the Chord Engine track and choose *Chord Engine* as the source, then add your instrument there.
3. Or drag the generated clip from **Drag MIDI** straight onto any MIDI track.

## Version 1.1
New parameter `voiceMode` (appended; older sets load with it Off and sound identical). With the mode Off the engine output is bit-identical to 1.0.

## Build
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Screenshots (Linux, `-DCE_BUILD_SCREENSHOT=ON`, run under `xvfb-run`): `ChordEngineScreenshot docs` writes `docs/voicing-*.png`.
Engine unit tests only: `-DCE_BUILD_TESTS=ON -DCE_TESTS_ONLY=ON`, then `ctest`.
CI (`.github/workflows/chord-engine.yml`) builds on Windows, runs pluginval (strictness 5) and builds the installer.
