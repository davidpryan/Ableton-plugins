# Grid Runner

A monophonic step pattern sequencer for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE.

Live Standard can't host third-party MIDI effects, so Grid Runner is an **instrument with MIDI output** (like Riff and Step and Drift Generator):

1. Put Grid Runner on a MIDI track and press play. The preview synth lets you hear the pattern straight away.
2. To play another instrument with it, create a second MIDI track, set **MIDI From** to the Grid Runner track and the lower chooser to *Grid Runner*, set Monitor to **In**, and turn the preview synth off.
3. Or drag **DRAG MIDI** into a clip slot to keep the selected pattern as a MIDI clip.

## Writing a pattern

- **Notes:** click or drag in the note area. Scroll to move up or down (five octaves above the root).
- **VEL:** drag to set velocity. Velocities of 112 and up are drawn in coral.
- **GATE / TIE:** switch steps on and off. A tie holds the note into the next step: the same pitch sustains, a different pitch is played legato (glide on a mono synth). Shift-click or right-click a note also ties it.
- **CURVE:** draw a second lane that is sent as a MIDI CC (74 by default), stepped or smooth. Use Live's MIDI mapping or your synth's CC input to point it at anything. *Bipolar* only draws a centre line.

## Patterns and playback

- 32 patterns (banks A to D, eight each), each with its own length (1 to 32), rate (1/2 to 1/64), play order and curve mode.
- **Pattern** is an automatable parameter. *Pattern change* sets whether a switch happens immediately, on the next beat or at the end of the pattern. *Low keys pick pattern* lets MIDI notes 0 to 31 select patterns.
- **Run mode:** Host (follows Live's transport), Free run, While held, Latch. *Keys transpose* moves the pattern by the key you play, relative to middle C.
- Root, scale (used by Random and for shading), transpose, gate length, swing, velocity offset, note mute (the curve keeps running) and MIDI channel.
- Tools: shift left or right, note and octave up or down, reverse, random notes, alter (swaps notes, keeps the rhythm), random curve, copy, paste, clear, undo and redo.
- 22 factory presets, plus your own (Documents/GridRunner/Presets).

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DGR_BUILD_TESTS=ON -DGR_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

Parameter IDs in `Source/Params.h` must never change after release.
