# Progression Pad

Chord pads with next-chord hints and a host-synced progression timeline for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE.

![Progression Pad](docs/editor.png)

Live Standard can't host third-party MIDI effects, so Progression Pad is an **instrument with MIDI output** (like Grid Runner):

1. Put it on a MIDI track and click a pad. The preview synth lets you hear it straight away.
2. To play another instrument with it, create a second MIDI track, set **MIDI From** to the Progression Pad track and the lower chooser to *Progression Pad*, set Monitor to **In**, and turn the preview synth off.
3. Or drag **DRAG MIDI** into a clip slot to keep the progression as a MIDI clip.

## Pads

- A **chord set** fills 16 pads. There are 24 sets grouped by style and mood, plus an empty one. Change the key at any time.
- After you play a chord, the other pads are shaded **strong, good, colour or leftfield** as the next move. The shading is worked out from the notes, so it still works for chords you have edited.
- **From a MIDI keyboard:** notes from C1, C3 and C5 upwards play the 16 pads. B0, B2 and B4 replay the selected chord. *Keys only select* makes the pad keys choose without sounding.

## Editing chords

*Edit chord* shows the pad's notes on the keyboard; click keys to add or remove them. *Learn* takes a chord you play. *Note velocity* sets each note's level (Shift for all). You can also change the named root, shift all notes, copy, paste (also between patterns), reset and clear. Edited chords are marked `*`. Alt-drag one pad onto another to copy it.

## Timeline

- Drag a pad onto the timeline, or double-click to add the selected chord. Drop on a chord's name to swap it and keep its length.
- Drag to move (Alt copies), drag the right edge to resize, double-click or drag off to delete.
- Snap from 1 bar to 1/16, 1 to 16 bars of 4/4, shuffle 50 to 75%, per-chord velocity, four-bar views and copying, and **REC** to play chords in live.
- Chords refer to pads, so loading another set reharmonises the whole progression.
- A pad played by hand takes over until the timeline reaches its next chord.

## Playback

Velocity (original or fixed, offset, key velocity), humanize velocity and timing, remove low bass, add root, inversion, drop 2 / drop 3 / wide voicings, smooth voice leading, note range, octave, and an optional **root note** on its own MIDI channel for a bass instrument.

Eight patterns, each with its own set, pads, settings and timeline. **Pattern**, **Selected Chord** and **Play Selected Chord** can be automated. 24 factory presets, plus your own (Documents/ProgressionPad/Presets).

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DPP_BUILD_TESTS=ON -DPP_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

Parameter IDs in `Source/Params.h` must never change after release.
