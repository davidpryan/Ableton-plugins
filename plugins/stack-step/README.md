# Stack Step

Polyphonic step sequencer for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It is our answer to
Reason's PolyStep Sequencer Player, with its own design and patterns.

Live Standard can't host third-party MIDI effects, so Stack Step is an **instrument with MIDI output** (like Drift
Generator and Riff and Step):

1. Put Stack Step on a MIDI track and press play. The built-in preview synth lets you hear it.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Stack Step track, choose *Stack Step*
   in the lower box, and set Monitor to **In**. Turn **Preview synth** off.
3. Or drag **DRAG MIDI** into a clip slot to keep the pattern as a MIDI clip.

## Using it

- **Notes:** click the grid to stack notes on a step (up to 12). Drag to the right to set the length, double-click or
  right-click to remove. Scroll to see other octaves. *Build a chord* fills the selected step with a shape in your key.
- **Lanes:** drag to draw velocity, gate (up to 16 steps), repeats (1-16), chance, nudge, strum amount and two control
  lanes. The **TIE** row holds the previous step's notes through this one. Right-drag resets.
- **Per step:** arpeggio, strum, chance (percentages or "1 of 4" style loop conditions), mute.
- **Control lanes:** each sends a MIDI CC, pitch bend or channel pressure, with adjustable lag.
- **Patterns:** 8 slots, each with variations A-D and its own key and scale. Each variation has its own length (1-32)
  and direction. Changes take effect at the end of the loop; variations can also switch by themselves.
- **Step record:** arm it and play. Keys held together stack on one step; releasing them moves on. *Rest* skips a step,
  *Tie* lengthens (press it while holding keys). **Live record** overdubs while the pattern plays.
- **Play it from keys:** *Runs with* chooses Live's transport, held keys, or free running. *Keys transpose* (held or
  latch) shifts the pattern, measured from the pattern's key above middle C, in semitones or within the key.
- **Riffs:** 33 factory presets load into the selected slot; they are also the plug-in's host programs.
  *Save* and *Open* keep all eight slots in a `.stackstep` file.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DSST_BUILD_TESTS=ON -DSST_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`
