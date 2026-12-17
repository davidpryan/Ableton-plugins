# Riser and Impact

Build-ups, risers, downlifters, impacts and braams, as a synth and as an FX (wave 2, product 48). JUCE 8, VST3 and AU (macOS), Windows installer, no samples: everything is synthesised.

**Modes**

| Mode | What it does |
|---|---|
| Riser | Noise and detuned saws behind a rising low-pass sweep. Tension sets the pitch climb, Curve shapes the build from linear to late-explosive. |
| Downlifter | The same engine in reverse: filter and pitch fall away. |
| Impact | Pitch-dropping sub, click, filtered noise crash and an optional pitched body thump, with an exponential tail. |
| Braam | Seven detuned saws with a sub, a fast pitch settle and a closing filter, for trailer-style brass stabs. |
| Build-up | A riser for the chosen length that lands on an impact (Impact Decay sets the tail). |

**Use as a synth.** Play a MIDI note (or press FIRE) and the sound plays out at the length you set, tempo-synced (1 beat to 8 bars) or in seconds. The note sets the pitch; four voices overlap. Note-off fades a riser or downlifter in 60 ms. Impacts, braams and build-ups play to the end.

**Use as an FX.** Enable the plug-in's audio input in the host. While a voice is running, the host audio is high-pass swept along with the riser (Input Sweep sets the amount), so a loop or a chord can build with the noise. With no voice active the input passes through bit-for-bit.

**Controls:** Mode, Length (or Sync Length), Tension, Curve, Tone, Noise, Filter Low/High, Resonance, Width, Drive, Detune, Sub, Impact Decay, Input Sweep, Reverb Mix/Size, Output. 39 factory presets (Riser, Downlifter, Impact, Braam, Build-up, FX) plus saveable user presets in `Documents/Riser and Impact/Presets`. The first eight parameters are the ones Live shows in Configure mode.

## Build

```
cmake -S plugins/riser-impact -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target RiserImpact_VST3
```

Engine tests need no JUCE: `cmake -S plugins/riser-impact -B build-tests -DRISER_BUILD_TESTS=ON -DRISER_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.

The Windows installer script is `installer/RiserImpact.iss`. CI (`.github/workflows/riser-impact.yml`) builds Windows and Linux with pluginval at strictness 5, builds the Windows installer, and builds an unsigned, ad-hoc-signed universal macOS VST3 + AU with auval and a `.pkg`.

## Audio-thread rules

Parameter pointers are cached in the constructor, the engine and reverb are preallocated, and `processBlock` allocates nothing (voice and effect scratch are fixed arrays; long blocks are rendered in 512-sample chunks).
