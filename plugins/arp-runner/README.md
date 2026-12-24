# Arp Runner

A monophonic arpeggiator for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's RPG-8, with its own code, layout and presets.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Arp Runner is an **instrument with MIDI output**:

1. Put Arp Runner on a MIDI track, arm it and hold a chord. The built-in preview synth plays the arpeggio.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Arp Runner track, pick *Arp Runner* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.
3. Or drag **Drag MIDI** onto a track to keep the last chord's arpeggio as a clip (1 to 16 bars).

On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

- **Direction:** up, down, up+down, random, or the order you played the keys.
- **Insert:** low note or high note between the others, three forward one back, four forward two back.
- **Octaves:** range of 1 to 4, shift of -3 to +3.
- **Hold:** the chord carries on after you let go, and a new chord replaces it. The sustain pedal does the same. Stopping Live's transport releases a held chord.
- **Rate:** 1/2 to 1/128 (with triplets and dotted values) locked to Live's grid, or 0.1 to 250 Hz free.
- **Gate** (up to a legato tie) and **shuffle**.
- **Velocity:** as played or fixed, plus an accent amount.
- **Repeat 1 Note:** off makes a lone held note sound once.
- **Pattern:** up to 16 steps, each on, rest or accent. With Rests on **Wait** the next note waits for the next step that plays; with **Skip** the rest uses that note up.
- **Arp On** off passes your notes straight through. Pitch bend, mod wheel and pressure are always forwarded.
- 24 factory presets, available from the plug-in and from Live's preset menu.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DAR_BUILD_TESTS=ON -DAR_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/ArpRunner.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
