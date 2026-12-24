# Riff Mutator

MIDI pattern mutator for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. Record or import a short
riff, make variations of it, and keep the ones you like. It is our answer to Reason's Pattern Mutator Player, with its
own design, riffs and code.

Live Standard can't host third-party MIDI effects, so Riff Mutator is an **instrument with MIDI output** (like Stack Step):

1. Put Riff Mutator on a MIDI track and press play. The built-in preview synth lets you hear it.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Riff Mutator track, choose
   *Riff Mutator* in the lower box, and set Monitor to **In**. Turn **Preview synth** off.
3. Or drag **DRAG MIDI OUT** into a clip slot to keep what you hear as a MIDI clip.

## Using it

- **Get a riff in:** load one of the factory riffs, drop a `.mid` file on the window (or **Import MIDI**), press
  **Record** and play while the transport runs, or use **Step record** (keys held together share a step; *Rest*, *Tie*,
  *Del*). You can also click notes into the piano roll; drag to lengthen, double-click or right-click to remove, and
  drag in the velocity strip.
- **Mutate:** every press gives a new variation of the original, never of the previous variation. `<` and `>` step back
  and forth, and the same number with the same settings always sounds the same. *Original / Mutation* compares.
- **Dials:** Rhythm (push, pull, syncopate, ratchet), Pitch (fifths when low, wider leaps when high), Octave, Order
  (swaps notes), Density (thin out or fill in), Length (shorten, lengthen, tie) and Accent (louder and softer notes).
  **Stray** scales them all. *Protect* keeps the first note or the notes on the beat where they are.
- **Scale lock:** pick a key and scale, or press *Detect key*. *Off* lets pitch move chromatically.
- **Patterns:** 8 slots, each with its own rate (1/1 to 1/64), length (1-128 steps) and shuffle. *Keep this variation*
  freezes what you hear into an empty slot (right-click a slot to overwrite it). A new slot starts at the loop end.
- **Auto Mutate:** a new variation every 1, 2, 4, 8 or 16 loops, tied to the song position so renders repeat.
- **Playing from keys:** *Plays with* is Live's transport, transport plus a held key, a held key, or free running.
  Keys can transpose (measured from middle C) and set velocity.
- **Extra outputs:** accented notes can go to their own MIDI channel, and two random MIDI CCs can follow each note.
- **Presets:** 25 factory riffs (also the plug-in's host programs). *Save* and *Open* keep all eight slots in a
  `.riffmutator` file.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DRM_BUILD_TESTS=ON -DRM_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`
