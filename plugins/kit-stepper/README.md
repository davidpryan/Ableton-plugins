# Kit Stepper

A ten-channel drum machine with its own step sequencer (VST3 and AU instrument with MIDI output),
in the spirit of a classic rack drum computer. All code, layout, sounds and patterns are original.

![Kit Stepper](screenshot.png)

## Use it in Live

Drop it on a MIDI track and press play. It follows Live's transport and plays the selected pattern.
With the transport stopped, **RUN** plays it at the Live tempo. Notes C1 to A1 play the ten channels,
so it also works as a plain drum instrument from a clip or Push.

## Channels

- Ten channels, each with a synthesised built-in sound (20 to choose from) or your own WAV, AIFF,
  FLAC or OGG (up to 30 s). Drop files on a row; several files fill consecutive rows.
- Level, pan, pitch (±24 semitones), length, velocity response (either direction), tone, sample start,
  gate mode, choke group, mute, solo and MIDI note.
- Each channel can go to its own stereo output (enable the extra outputs in Live's routing).

Saved sets keep the **path** to your samples, not the audio. If a file has moved, the row shows
"missing" and plays the built-in sound.

## Sequencer

- Up to 64 steps per pattern; step size 1/2 to 1/64 with triplets.
- Three hit strengths (soft, medium, hard) shown by how full a step is, and flam with adjustable gap.
  Click to add, click again or right-click to remove, drag to paint, shift-click for a flam.
- Shuffle per pattern, with one shared amount.
- 32 patterns in banks A to D. The **Pattern** parameter can be automated; a change made while playing
  lands on the next bar.
- Copy, paste, clear, shift, randomise, alter, double, undo and redo.

## Getting the pattern out

**MIDI OUT** sends the pattern live as notes (route another MIDI track from Kit Stepper).
**DRAG MIDI** drags the current pattern onto a track as a clip.

## Presets

16 factory kits with three patterns each (A1 groove, A2 variation, A3 fill). They appear in Live's
preset menu and on Push. **Save** and **Load** keep your own kits as `.kitstepper` files.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

`-DKS_BUILD_TESTS=ON` adds the engine tests (`-DKS_TESTS_ONLY=ON` skips JUCE).
`-DKS_PROCESSOR_TEST=ON` adds a headless processor test that can also render the editor.
