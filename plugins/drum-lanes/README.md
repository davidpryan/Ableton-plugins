# Drum Lanes

An eight-lane MIDI drum step sequencer for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It answers the job of Reason's Drum Sequencer Player with original code, layout and patterns.

Live Standard can't host third-party MIDI effects, so Drum Lanes is built as an **instrument with MIDI output**:

1. Put Drum Lanes on a MIDI track and press Play. Its preview kit lets you hear the pattern straight away.
2. To drive your own drums: add a second MIDI track with a Drum Rack, set **MIDI From** to the Drum Lanes track, choose *Drum Lanes* in the lower chooser and set Monitor to **In**. Switch the preview kit off.
3. Or drag **DRAG MIDI** into a clip slot to commit the current pattern as a clip (1 to 16 bars).

## What it does

- 8 lanes, 16 steps, 8 patterns (A to H) with copy and paste.
- Per step: velocity, repeat (1 to 4) and chance. Use the Steps, Velocity, Repeat and Chance views.
- Per lane and per pattern: length (1 to 16), step time (1/2 to 1/64, with triplets), direction (forward, reverse, ping-pong, random) and slide (early or late by up to half a step).
- Per lane: output note (defaults match the first pads of a Drum Rack), mute, solo, rotate, random and alter.
- Shuffle, gate, overall chance and velocity. Pattern changes happen instantly, on the next beat or on the next bar.
- Patterns can be automated with the Pattern parameter, or picked with MIDI notes 24 to 31.
- Follows Live's transport, or runs free. 12 factory presets, user presets in `Documents/DrumLanes/Presets`, undo and redo.
- Playback depends only on the song position and the seed, so loops and re-renders sound the same.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DrumLanes_VST3
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DDL_BUILD_TESTS=ON -DDL_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

`-DDL_BUILD_TESTS=ON` also builds `processor_test`, which drives the plug-in with a fake transport and can write an editor screenshot: `processor_test editor.png`.

Parameter IDs and the saved pattern format must not change after release.
