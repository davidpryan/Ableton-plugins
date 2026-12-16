# Motion FX

A rhythmic movement effect for Ableton Live (VST3 on Windows and macOS, plus AU on macOS) built with JUCE.
It covers the plan's product 24: drawn-LFO shapers (ShaperBox-style), real-time half-time (HalfTime-style)
and a glitch step sequencer (Glitch 2-style) in one plug-in. The signal runs Glitch, then Half-Time, then Shapers.

## Shapers

Four lanes, each with its own drawn shape.

- **Draw the shape**: click to add a point, drag to move it, double-click or right-click to delete it.
  Drag the small ring in the middle of a segment to bend it (double-click the ring to straighten it).
  Shift-drag paints flat steps on the grid. Grid snaps new points (hold Alt to place freely).
- **Shape tools**: 16 starting shapes (Sine, Duck, Gate 8ths, 3+3+2, Stairs, Wobble and more), Invert, Mirror,
  Clear, Random steps, and Copy/Paste between lanes.
- **Targets**: Volume, Low-pass, High-pass, Band-pass, Pan, Width, Crush, Drive, Wobble (pitch-bending delay).
  The top of the curve means "no effect" and the bottom means "full effect", so Depth sets how far the lane can go.
  Pan, Width and Band-pass treat the middle of the curve as centre.
- **Band**: run a lane on the whole signal or on the Low, Mid or High band. The 3-band crossover
  (Linkwitz-Riley, adjustable Lo X and Hi X) sums back flat, so a flat lane changes nothing.
- **Trigger**: *Sync* locks the shape to the song position, *Free* loops at its own rate,
  *Audio* plays the shape once each time the input has a hit above Thresh (a kick-style ducker on any track),
  and *MIDI* plays it once for each note sent to the plug-in.
- **Rate**: 8 bars to 1/32 with dotted and triplet values, or 0.05 to 20 Hz with Sync off. Phase offsets the start.
- **Smooth** softens hard steps so square shapes don't click. **Mix** blends with the dry signal.

## Half-Time

Plays the input back slower and jumps back to "now" at the start of every cycle, so it stays in time with the song.

- **Speed**: 1/2, 2/3, 1/3 or 1/4. **Cycle**: 1 beat, 2 beats, 1 bar or 2 bars (locked to the host bar when playing).
- **Mode**: *Tape* drops the pitch like a slowed record. *Keep Pitch* uses overlapping grains to slow down without dropping the pitch.
- **Smooth** crossfades each cycle restart, **Tone** darkens the slowed signal, **Mix** blends with dry.
- **Tape Stop** glides playback to a stop over the Stop time and spins back up when released. It works with Half-Time off too,
  so you can automate it for drops.

## Glitch

A 16-step sequencer locked to the host. Each step fires one of 8 effects:
Repeat (stutter a slice), Reverse (the previous step backwards), Tape Stop, Slow (half speed), Octave Up, Crush, Gate and Filter (a resonant sweep down).

- Click a step to pick its effect, right-click to clear it, scroll to cycle through effects.
- **Step** (1/4 to 1/32 with triplets), **Length** (1 to 16 steps), **Repeat** (slice size for Repeat, Octave Up and Gate).
- **Chance**: the chance each programmed step fires. **Vary**: the chance a step swaps to a random effect.
- **Crush** and **Reso** set the Crush and Filter steps. Steps fade in and out over 2 ms so they butt together without clicks.

## Presets

33 factory presets in categories (Duck, Gate, Filter, Space, Texture, Half-Time, Glitch), each with its shapes, plus user presets.
User presets are `.mfxpreset` files in `Documents/Motion FX/Presets`, and they save the drawn shapes.

The first eight parameters (Lane 1 Depth, Lane 2 Depth, Half-Time, Half-Time Mix, Tape Stop, Glitch, Glitch Mix, Output)
are the ones Live shows first in Configure mode and on Push.

## Using it in Live

- Put it on any audio track or the master. It reports no latency.
- For the *MIDI* trigger, make a MIDI track, set its output to the Motion FX track, and pick "Motion FX" in the second chooser.
- Sync and the Glitch sequencer follow Live's transport. When Live is stopped they run from an internal clock at the last tempo.

## Building

```
cmake -S plugins/motion-fx -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MotionFX_VST3
```

On macOS, add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for a universal build and also build `MotionFX_AU`.

The engine (`Source/MotionEngine.h`, `Source/Shape.h`) has no JUCE dependency, so its tests build on their own:

```
cmake -S plugins/motion-fx -B build-tests -DMOTIONFX_BUILD_TESTS=ON -DMOTIONFX_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

CI (`.github/workflows/motion-fx.yml`) runs the engine tests, builds the VST3 on Windows, Linux and macOS (universal, plus the AU),
runs pluginval at strictness 5 on every format and `auval -strict` on the AU, and uploads the builds.

## Installer

Windows: build in Release, then compile `installer/MotionFX.iss` with Inno Setup. It installs to `C:\Program Files\Common Files\VST3`.

macOS: unzip the `MotionFX-macOS-vst3-au` CI artifact and copy `Motion FX.vst3` to `/Library/Audio/Plug-Ins/VST3`
and `Motion FX.component` to `/Library/Audio/Plug-Ins/Components`. The builds are ad-hoc signed, not notarized,
so the first time you may need to allow them in System Settings > Privacy & Security.
