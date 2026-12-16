# Echo Lab

A multi-style delay for Ableton Live (VST3, Windows) built with JUCE. It covers the plan's product 12:
tape, BBD, analog and digital delays, plus pitch-glitch and gated delays, in one plug-in.

## Styles

| Style | Character |
| --- | --- |
| Digital | Clean repeats. Only the low/high cut shape them. |
| Tape | Wow, flutter and noise, tape saturation, repeats that get darker with Age. |
| BBD | Bucket-brigade bandwidth: the longer the delay, the darker it gets. Chorused, with clock hiss. |
| Analog | Warm saturation and a soft top end, a little drift. |

## Modes

- **Stereo**: both channels delay independently with the same time.
- **Ping-Pong**: echoes bounce left, right, left.
- **Dual**: the right channel uses its own time (Right Ratio, 0.25x to 4x).
- **Rhythm**: eight multi-tap patterns (Triple, Dotted, Gallop, Skip, Hold-Up, Bounce, Waltz, Cascade), each tap with its own level and pan.

## Controls

- **Time / Note / Sync**: free time (1 ms to 2 s) or a tempo-synced note value from 1/32 to 1 bar, with triplets and dotted values.
- **Feedback**: up to 110%. The loop is soft-limited so self-oscillation stays controlled.
- **Low Cut / High Cut / Drive / Age**: shape every repeat inside the loop.
- **Mod Depth / Rate, Width**: delay-time modulation (chorus on BBD, wobble on Tape) and stereo width.
- **Duck**: lowers the echoes while the input plays, then lets them back in.
- **Freeze**: holds the current echoes and mutes the input.
- **Pitch**: shifts every repeat, so +12 climbs an octave per echo. **Reverse** plays each repeat backwards.
  **Random** adds random pitch jumps. **Glitch** adds stutters that loop a slice of the delay line.
- **Step gate**: 16 steps, synced to the host, with length, division, depth, attack and release. It can gate the delay input (Send) or the echoes (Wet).

## Presets

52 factory presets in categories (Tape, BBD, Analog, Digital, Rhythm, Pitch, Glitch, Gated, Vocal, Ambient) plus user presets.
User presets are saved as `.elpreset` files in `Documents/Echo Lab/Presets`.

The first eight parameters (Mix, Feedback, Time, Note, Sync, High Cut, Low Cut, Drive) are the ones Live shows first in Configure mode and on Push.

## Building

```
cmake -S plugins/echo-lab -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target EchoLab_VST3
```

The engine (`Source/EchoEngine.h`) has no JUCE dependency, so its tests build on their own:

```
cmake -S plugins/echo-lab -B build-tests -DECHO_BUILD_TESTS=ON -DECHO_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

CI (`.github/workflows/echo-lab.yml`) runs the engine tests, builds the VST3 on Windows and Linux, runs pluginval at strictness 5 and uploads the VST3.

## Installer

Build the plug-in in Release, then compile `installer/EchoLab.iss` with Inno Setup. It installs to `C:\Program Files\Common Files\VST3`.
