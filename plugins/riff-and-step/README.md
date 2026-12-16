# Riff and Step

A riff generator and multi-lane step sequencer for Ableton Live (Windows VST3). It combines the ideas of
generative riff tools (per-parameter dice, locks, re-roll) and lane-based sequencers (independent lane lengths,
polymeter, CC lanes, probability, ratchets), with its own look and its own code.

Live Standard can't host third-party MIDI effects, so Riff and Step is built as an **instrument with MIDI output**:

1. Put Riff and Step on a MIDI track (it has a built-in preview synth so you hear it straight away).
2. To play another instrument with it: create a second MIDI track, set **MIDI From** to the Riff and Step track
   and the lower chooser to *Riff and Step*, and set Monitor to **In**.
3. Or press and drag **Drag MIDI** into a clip slot to commit the pattern as a real MIDI clip.

## Features
- **10 lanes**: Gate (rest/note/tie), Pitch (scale degrees), Octave, Velocity, Length, Chance, Ratchet, Slide, CC A, CC B.
- **Per-lane length 1-32 (polymeter), direction (forward, reverse, ping-pong, random) and speed (/4 to x4).**
- **Riff generator**: 5 styles (Random, Walk, Chord Tones, Motif, Bass) with density, repeats, leaps, contour, range,
  octave jumps, accents, velocity spread, length variation, slides, ties, ratchets and chance variation.
- **Dice per lane**, **lock steps** (shift/right-click) and **lock lanes**, **Evolve** (mutate a fraction of unlocked steps), **Euclidean** rhythm fill.
- 22 scales and 12 roots; pitch lane follows scale/root changes. Swing, gate, humanize, global chance, seed.
- Follow incoming MIDI (transposes the pattern), Always / While held / Latch triggering, restart on note.
- CC lanes output any controller number on any MIDI channel.
- 54 factory presets, user presets (Documents/RiffAndStep/Presets), A/B compare, pattern undo/redo.
- Drag MIDI export of 1-64 bars, including CC data.
- Piano-roll preview of exactly what will play, with playhead.
- Pattern is stateless/deterministic: loops, jumps, freeze and export all render identically.

## Build
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Engine tests (no JUCE): `cmake -S . -B build-tests -DRS_BUILD_TESTS=ON -DRS_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/RiffAndStep.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
