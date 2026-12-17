# Shared analog-modelling library

Header-only C++17, no JUCE, no dependencies. Used by **Character** (its colour unit and band styles) and meant for **Console Strip** and the **Compressor** upgrade, so the analog colour sounds the same across the plug-ins.

Every model runs per sample at whatever rate you give it (run it oversampled for clean saturation), is unity gain at low level, and takes its drive as a linear gain.

| Header | What's in it |
|---|---|
| `AnalogDsp.h` | One-pole and biquad filters (RBJ, with shelves and a magnitude probe), pink noise, PRNG, fractional delay line with Hermite interpolation, envelope follower, finite check that survives `-ffast-math` |
| `Hysteresis.h` | Jiles-Atherton magnetic hysteresis solved with RK2 (after Chowdhury, DAFx 2019), with an anhysteretic curve for displays and a small-signal gain calibration |
| `TapeMachine.h` | Stereo tape machine: record/playback emphasis, hysteresis, head bump, gap loss, bias, wow and flutter on one transport, hiss, four machine voicings, four speeds, constant latency (`latencySamples()`) |
| `Tube.h` | Koren triode tables (12AX7, 12AT7, 12AU7) solved against the load line, `TriodeStage` (grid conduction, blocking, sag, Miller and coupling filters), pentode knee, `TubeUnit` with four voicings |
| `Console.h` | Iron `Transformer`, `ConsoleChannel` (British N, British E, American A, Tube Desk: amp stage, slew limiting, tonal fingerprint, per-channel tolerances, noise) and `ConsoleUnit` (stereo, crosstalk) |
| `Inflator.h` | Inflator curve (`inflate()`) and a stereo unit with clip and three-band split |
| `Destroy.h` | Crushing compressor, starved gating, bit and sample-rate reduction, darkness filter |
| `Fuzz.h` | Germanium, muff and octave fuzz curves |

## Using it in a plug-in

Add the folder to the include path and to the plug-in's CI path filter:

```cmake
target_include_directories(MyPlugin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../shared)
```

```yaml
on:
  push:
    paths: ['plugins/my-plugin/**', 'shared/analog/**', '.github/workflows/my-plugin.yml']
```

```cpp
#include "analog/Console.h"
analog::ConsoleChannel ch;
ch.prepare(sampleRate * oversampling, channelIndex);
ch.setModel(analog::ConsoleChannel::BritishN, 0.3f);
y = ch.process(x, analog::dbToGain(driveDb), 0.0f);
```

Construct `TapeMachine` and call `TriodeTable::get()` off the audio thread: both build lookup tables on first use. Character's engine tests (`plugins/character/Tests/engine_test.cpp`) cover every model: latency and dry alignment, harmonics, head bump, speed and bias behaviour, wow, crosstalk, inflator transparency, aliasing from rate reduction, and click-free switching.
