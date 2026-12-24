# Drum Terrain

A map-based drum generator for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It answers the job of Reason's Beat Map Player with original code, map data, layout and presets.

Live Standard can't host third-party MIDI effects, so Drum Terrain is built as an **instrument with MIDI output**:

1. Put Drum Terrain on a MIDI track and press Play. Its preview kit lets you hear the beat straight away.
2. To drive your own drums: add a second MIDI track with a Drum Rack, set **MIDI From** to the Drum Terrain track, choose *Drum Terrain* in the lower chooser and set Monitor to **In**. Switch the preview kit off.
3. Or drag **DRAG MIDI** into a clip slot to get 1 to 16 bars as a clip you can edit.

## What it does

- Four maps (Foundry, Breakwater, Halfmoon, Tidepool). Drag the point to blend between patterns: right syncopates the kick, up syncopates the snare, hat and percussion change with both.
- Four parts (kick, snare, hat, percussion), each with Density, Accent, Random, Mute and Lock Pos (holds that part at one map position).
- Echo: a second note per part, half way between its hits, with its own level and output note.
- Eight output notes, set by dragging or with Learn Key. Click a lamp to hear the note.
- Rate (1/8 to 1/32), shuffle (50 to 75%), gate, Reset Step (1 to 64), Spawn XY, Random Density, New Random Take.
- MIDI note 24 restarts the beat on the next step. **On** can be automated to start and stop it.
- Map, position, locks and every amount are parameters, so Live can automate and map them.
- Follows Live's transport or runs free. 14 factory presets, user presets in `Documents/DrumTerrain/Presets`, undo and redo.
- Playback depends only on the song position, the settings and the random seed, so loops and re-renders sound the same.

## Differences from the Reason device

VST3 has no CV or gate jacks, so Live's automation and mapping stand in for them. Shuffle is set on the plug-in because Live doesn't share its groove amount with plug-ins.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DrumTerrain_VST3
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DDT_BUILD_TESTS=ON -DDT_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

`-DDT_BUILD_TESTS=ON` also builds `processor_test`, which drives the plug-in with a fake transport and can write an editor screenshot: `processor_test editor.png`.

Parameter IDs must not change after release. Changing `Source/Engine/MapData.h` changes how saved Sets sound.
