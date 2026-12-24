# Note Shaper

A note filter and reshaper for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's Note Tool, with its own code, layout and presets.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Note Shaper is an **instrument with MIDI output**:

1. Put Note Shaper on a MIDI track, arm it and play. The built-in preview synth plays the result.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Note Shaper track, pick *Note Shaper* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.

On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

**Sieve** (which notes get through), by pitch, velocity, or both, each of which can be flipped. Drag on the note map to draw the window.

- **Sieve, then shape:** notes outside the window are removed, the rest are shaped.
- **Shape, then sieve:** the window applies to the shaped notes.
- **Shape sieved only:** notes outside the window pass through unchanged.

**Shape**, each part with its own on/off:

- **Pitch:** shift by up to 24 semitones, or send every note to one pitch.
- **Octave:** -3 to +3.
- **Velocity:** a five-point curve, then add, fix or scale (1 to 800%), then a floor and ceiling.
- **Length:** at least, at most or exactly a note value from a single pulse to a whole note, at Live's tempo.
- **Voices:** 1 to 16 notes at once; when full, the first, lowest, highest or latest notes win.
- **Hold:** everything, latch (press again to stop) or chord (the next chord replaces it). Stopping Live's transport or **Clear** lets go.
- **Delay:** up to 500 ms.

**Spill CH** sends the notes that were sieved out, or lost to the voice limit, to a second MIDI channel, so they can play a different instrument. Pitch bend, mod wheel, sustain pedal and pressure are forwarded on the output channel.

26 factory presets, available from the plug-in and from Live's preset menu.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DNS_BUILD_TESTS=ON -DNS_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/NoteShaper.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
