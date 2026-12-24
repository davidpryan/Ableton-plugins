# Note Trails

A MIDI echo for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's Note Echo, with its own code, layout and presets.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Note Trails is an **instrument with MIDI output**:

1. Put Note Trails on a MIDI track, arm it and play. The built-in preview synth plays the notes and their echoes.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Note Trails track, pick *Note Trails* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.
3. Or drag **Drag MIDI** onto a track to keep the last chord and its trail as a clip.

On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

- **Delay:** 1/2 to 1/128 (with triplets and dotted values) at Live's tempo, or 0 to 1000 ms free. At 0 ms the repeats stack into a chord. Repeats follow the played note's timing, not Live's grid.
- **Repeats:** 0 to 16.
- **Velocity:** 10 to 200% per repeat, in even steps or compounding. A repeat that fades to nothing is silent.
- **Pitch:** -12 to +12 semitones added on every repeat. Repeats pushed outside the MIDI range are silent.
- **Scale Lock:** moves repeats to the nearest note of a chosen scale and root (ties go the way the trail is heading). The played note is never changed.
- **Note Length:** repeats as long as the played note, or a fixed share of the delay.
- **Steps:** click a column to mute the played note or any repeat.
- **Echo On** off passes new notes straight through while earlier trails ring out.
- Polyphonic. The sustain pedal, pitch bend, mod wheel and other controllers are forwarded unechoed.
- 24 factory presets, available from the plug-in and from Live's preset menu.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DNT_BUILD_TESTS=ON -DNT_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/NoteTrails.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
