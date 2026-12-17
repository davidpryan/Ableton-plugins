# Drift Generator

Generative ambient MIDI for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It is product 49 of the plan.

Four loops with **different phrase lengths** (1 to 64 steps) and step rates play against one clock, so they slide in and out of phase and the music never quite repeats (the idea behind Eno's tape loops). Each loop has a **probability field** across its steps, an optional **Euclidean** rhythm, a pitch pool in your scale, and a **Drift** control that decides how much the phrase mutates from one cycle to the next.

Live Standard can't host third-party MIDI effects, so Drift Generator is built as an **instrument with MIDI output** (the same pattern as Chord Engine and Riff and Step):

1. Put Drift Generator on a MIDI track. It has a built-in preview synth with reverb, so you hear it straight away.
2. To play another instrument with it: create a second MIDI track, set **MIDI From** to the Drift Generator track and the lower chooser to *Drift Generator*, and set Monitor to **In**. Turn the preview synth off.
3. Or drag **Drag MIDI** into a clip slot to commit the loops as a real MIDI clip (1 to 64 bars).

## What it does

- **4 loops**, each with length, phase, step rate (1/16 to 2 bars), octave, density, note length (in steps, so notes overlap into soft chords) and its own MIDI channel, so each loop can drive a different instrument.
- **Probability fields**: per-step chance shaped by a field (flat, ramps, arch, valley, accents, scatter, waves) with a depth control. Bars show the chance of each step, a gold outline is the playhead.
- **Euclidean rhythms**: pulses and rotation, blended into the field with a mix control (0 ignores it, 100% plays only the Euclidean hits).
- **Drift**: 0 repeats the phrase exactly, 100% re-rolls every note each cycle. Pitch pool in scale degrees with a chord-tone bias.
- 14 scales (several pentatonic, whole tone, Hirajoshi, Insen), 12 roots, transpose, global chance, humanize timing and velocity, seed.
- Trigger modes: **Host** (plays while Live plays), **Free run**, **Held**, **Latch**. Follow MIDI transposes the loops by the key you play.
- 33 factory presets in 7 categories (Airports, Pulse, Bells, Pads, Dark, Sparse, Euclid), user presets (Documents/DriftGenerator/Presets), A/B compare, undo/redo.
- A 32-beat preview shows exactly what all four loops will play next.
- Everything is a pure function of seed and position: loops, jumps, freeze and Drag MIDI export all render identically.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DDG_BUILD_TESTS=ON -DDG_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/DriftGenerator.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release. The first eight host automation slots are the four loop densities, scale, root, chance and transpose.
