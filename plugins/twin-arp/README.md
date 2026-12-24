# Twin Arp

Two polyphonic arpeggiators playing from one keyboard, for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's Dual Arpeggio player, with its own code, layout and presets.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Twin Arp is an **instrument with MIDI output**:

1. Put Twin Arp on a MIDI track, arm it and hold a chord. The built-in preview synth plays both arpeggios.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Twin Arp track, pick *Twin Arp* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.
3. Or drag **Drag MIDI** onto a track to keep the last chord's arpeggios as a clip (1 to 16 bars).

On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

Arp A and Arp B each have their own:

- **Key range** (From, To, or Learn by playing the two ends). **Layer** gives both the whole keyboard and **Split** divides it at C3. Keys outside both ranges play straight through.
- **Rate:** 8 bars to 1/64, with triplets and odd lengths (5/4, 7/4, 3/16 and so on), locked to Live's tempo.
- **Direction:** up, down, up+down, random, or the order you played.
- **Octaves** (1 to 4), **Repeat** (every note twice) and **Hold** (the sustain pedal holds too).
- **Steps:** restart the run every 1 to 16 steps.
- **Pattern:** a 16-step grid with four rows, one per held note from the lowest up. Each note is a third, two thirds or a full step long, and full notes side by side tie when Gate is 100% or more. Direction moves through the steps, and each pass climbs one octave of the range.
- **Velocity lane:** as played, or drawn per step (a step at zero is silent).
- **Shift** (-16 to +16 steps), **transpose** (-24 to +24), **gate** (25% to 400%), **shuffle** and MIDI output channel.

While Live is stopped the arpeggios run at Live's tempo. When it plays they lock to the grid; steps longer than a beat start on the beat you play.

There are 24 factory presets, in the plug-in and in Live's preset menu.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DTW_BUILD_TESTS=ON -DTW_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/TwinArp.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
