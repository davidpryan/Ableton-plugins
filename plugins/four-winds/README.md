# Four Winds

Four independent note generators (North, East, South and West) that make melodies, rhythms and harmonies together in one key and scale. VST3 on Windows, VST3 and AU on macOS, built with JUCE.

Live Standard can't host third-party MIDI effects, so Four Winds is an **instrument with MIDI output**:

1. Put Four Winds on a MIDI track and press play. The preview synth lets you hear it straight away.
2. To play another instrument with it, create a second MIDI track, set **MIDI From** to the Four Winds track and the lower chooser to *Four Winds*, set Monitor to **In**, and turn the preview synth off.
3. Or drag **DRAG MIDI** into a clip slot to keep the lines as a clip (four cycles when *Evolve* is on).

## Each line

- **Rate** (1/2 to 1/128, with dotted, triplet and shuffle), **Steps** (1 to 32), **Pattern** (notes spread evenly over the steps) and **Shift** (up to four 1/16 steps).
- **Pat vary** adds or removes notes at random; **Bias** leans it towards adding or removing.
- **Length** (10 to 200%) and **Velocity**, each with its own random amount.
- **Pitch vary**, **Spread**, **Range up / down** and **Offset**. At zero pitch vary the line plays only the base note.

## All lines

- **Play:** Song (follows Live), Free run, Keys held (the note you hold is the base note, starting on the 1/16 grid) or Keys latch.
- **Cycle:** all lines restart after 1 to 32 sixteenths.
- **Variation:** each number is a repeatable set of random choices. With **Evolve** on, every cycle differs but a song position always sounds the same. **Master vary** scales every random amount.
- **Freeze:** drag across the display to repeat that part unchanged, even while you turn knobs. *Re-take freeze* captures the current settings. A line with *Freezes* off stays live.
- **Output:** Poly, Mono high, Mono low, Mono last or Mono line (lower-numbered lines win).
- Base note, key, 16 scales, To scale, Octave, MIDI channel (optionally one channel per line) and Mute.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DFW_BUILD_TESTS=ON -DFW_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

Parameter IDs in `Source/Params.h` must never change after release.
