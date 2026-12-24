# Dice Notes

A MIDI note randomizer for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's Random Tool Player, with its own code, layout and presets.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Dice Notes is an **instrument with MIDI output**:

1. Put Dice Notes on a MIDI track and play it from your controller or a clip. The built-in preview synth plays the result.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Dice Notes track, pick *Dice Notes* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.
3. Or drag **Drag MIDI** onto a track to keep the last 1 to 16 bars of output as a clip.

On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

Each section has its own chance, so it changes only some of the notes.

- **Play:** chance that a note sounds. **Conditional** adds a pattern of 2 to 8 steps that lets notes through by their place in the line, restarting on play, after a pause, or never. Rejected notes are dropped or sent to another MIDI channel.
- **Pitch:** a number of semitones around the played note, anywhere between two notes, or one set note. Results stay in the chosen key and scale; **Snap All** moves the untouched notes too.
- **Octave:** jumps of 1 to 4 octaves, up, down or both.
- **Velocity:** offset, between two values, or set.
- **Timing:** a random delay of up to 250 ms. Notes are only ever moved later, because a live note can't be moved earlier.
- **Length:** set, between two note values, stretched after you let go, or cut short.
- **Sync Chance:** one roll decides pitch, octave, velocity, timing and length together.
- **Chords As One:** notes struck together play or drop together.
- **Repeat:** *Free* rolls new dice every time. *Song Position* gives the same result wherever the song is at the same spot (stopped, it counts notes). *Note Order* gives the same result for the same run of notes, counted from when Play is pressed or the loop jumps back. Both use the **Seed**; **Roll** picks a new one.
- **Dice On** off passes your notes straight through. Sustain, pitch bend, mod wheel and pressure are always forwarded.
- 24 factory presets, available from the plug-in and from Live's preset menu.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DDN_BUILD_TESTS=ON -DDN_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/DiceNotes.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
