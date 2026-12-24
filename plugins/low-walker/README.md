# Low Walker

A bassline generator for Ableton Live (VST3 for Windows and macOS, AU on macOS). It writes a looping bass line,
follows the root of the notes or chords you play, and lets you edit the result step by step.
The code, layout, rhythms and presets are original.

Live can't host third-party MIDI effects, so Low Walker is an **instrument with MIDI output**:

1. Put Low Walker on a MIDI track and press play (it has a built-in preview synth).
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Low Walker track and the lower
   chooser to *Low Walker*, and set Monitor to **In**.
3. Or drag **Drag MIDI** onto a MIDI track to make a clip.

## Playing it
- **Seq** runs with the transport. **Seq + Key** also needs a held key. **Key** plays only while you hold a key, from the start.
  **Run** auditions without either.
- **Follow pitch** moves the line to the root of the held note or chord (inversions are recognised) and keeps it after release.
  **Match minor chords** darkens the line under a minor chord. **Follow velocity** follows how hard you play.
- In Seq mode with both follow switches off, your notes pass through.

## Making lines
- **Rhythm:** two banks of 64 on-beat and 64 off-beat rhythms on an XY pad, with velocity and length for each type.
- **Variation:** square, pulse and ramp shapes (x1, x2, x4, and inverted) that add or remove notes across the pattern.
- **Melody:** note range, minorness (0 to 4), line number and movement. **Slides** and **Accents** set their chances.
- **Pattern:** root, 16 to 64 steps, rates from 1/1 to 1/64, shuffle, shift. Eight patterns, with copy, clear and randomize.
  The Pattern parameter can be automated.
- **Editing:** drag pitch bars, click or drag the note circles (on/off, velocity), click the squares to tie or slide.
  **Hold Rhythm** and **Hold Pitch** keep that part fixed while you turn the generator.

30 factory presets (also in Live's device preset menu), and `.lowwalker` files for your own.

## Build
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Engine tests (no JUCE): `cmake -S . -B build-tests -DLW_BUILD_TESTS=ON -DLW_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

Processor check and editor screenshot: configure with `-DLW_BUILD_CHECK=ON`, build `LowWalkerCheck`, run it with an output folder.
Parameter IDs in `Source/Params.h` must never change after release.
