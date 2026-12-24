# Arp Weaver

A two-layer chord arpeggiator for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It does the job of Reason's Arpeggio Lab Player, with its own code, layout, patterns and presets.

Hold a chord. The **Warp** plays a steady pulse from some of its notes, and the **Weft** weaves a melody through the gaps with the others.

## Using it in Live

Live Standard can't host third-party MIDI effects, so Arp Weaver is an **instrument with MIDI output**:

1. Put Arp Weaver on a MIDI track, arm it and hold a chord. The built-in preview synth plays the pattern.
2. To play another instrument: add a second MIDI track, set **MIDI From** to the Arp Weaver track, pick *Arp Weaver* in the lower chooser and set Monitor to **In**. Turn **Preview Synth** off.
3. Or drag **Drag MIDI** onto a track to keep the pattern of the last chord as a clip (1 to 16 bars).

Warp and Weft can use different MIDI channels, so two instrument tracks can each take one layer (pick the channel in **MIDI From**). On a Mac use the VST3: Live can't take MIDI out of an AU.

## What it does

- **Warp:** 64 rhythm patterns (0 is silent) using one, two or three notes of the chord. Note length up to 400% or hold, velocity as an offset or fixed, octave -2 to +2.
- **Weft:** 40 shapes, a density control that fills the steps the warp leaves free, a rhythm shift of -16 to +16 steps, and its own length, velocity and octave. At octave 0 it never doubles a warp pitch.
- A layer that is switched off is silent but the other one plays as before.
- **Ratchet:** mutes, or repeats and arpeggiates, a share of the steps. **Octave Jump:** moves a share of the notes up or down. Each can be limited to the weft, and **New Seed** picks different steps. The choice is saved with the Live set.
- **Rate** 1/1 to 1/64 locked to the host tempo, 4 to 64 **steps**, **shuffle** 50 to 75% and **humanize**.
- **Hold:** off, add (keeps adding notes), replace (a new chord takes over), while held (the chord stays while any key is down) and toggle (press a key again to remove it). **Clear** releases everything, and so does stopping the transport for released notes.
- **Pattern position:** restart with each new chord, or follow the song.
- **Randomize** changes the layers that are switched on.
- Every control can be automated or mapped. 26 factory presets, available from the plug-in and from Live's preset menu.

Not covered: Reason's CV inputs and outputs. Use host automation in place of the inputs, and the two MIDI channels in place of the separate outputs.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Engine tests (no JUCE): `cmake -S . -B build-tests -DAW_BUILD_TESTS=ON -DAW_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`

The installer (`installer/ArpWeaver.iss`, Inno Setup) copies the VST3 to `C:\Program Files\Common Files\VST3`.
Parameter IDs in `Source/Params.h` must never change after release.
