# Bloom Verb

A six-engine reverb for Ableton Live (Windows VST3, also builds as Standalone). Original code and design; the feature set follows the build plan's references (ValhallaShimmer, Blackhole, Ableton Hybrid Reverb, convolution reverbs).

| Mode | What it is |
|---|---|
| Shimmer | 8-line feedback delay network with two pitch-shifted voices inside the loop (default +12 / +7 semitones), tone filter, infinite freeze |
| Vintage | Dattorro-style plate topology; Plate, Chamber, Hall 70s, Hall 80s, plus an Age control (sample-rate and bit reduction, saturation) |
| Natural | Early-reflection pattern plus FDN tail; Room, Studio, Hall, Church; early level control |
| Space | Very long, heavily modulated FDN; Gravity (negative blooms in, positive collapses) and Kill |
| Convolution | Zero-latency partitioned convolver; 7 built-in generated IRs plus your own file (WAV/AIFF/FLAC/OGG), stretch and length |
| Reverse | Reverse swell, free-running or locked to host tempo and position, with swell shape and a reverb tail |

Shared on every mode: Mix, Decay (0.1-60 s or Freeze), Size, Pre-Delay, **Bloom** (fades the reverb in after each new note), Diffusion, Mod Depth/Rate, Hi Damp, Bass Mult, Low/High Cut, Duck (optional sidechain input in Live), Width, Output, Kill.
64 factory presets, user presets in `Documents/BloomVerb/Presets`, A/B compare, undo/redo, hover help on every control, resizable UI. Parameters are ordered so Mode, Mix, Decay, Size, Pre-Delay, Shimmer, Bloom, Freeze take Live's first eight Configure/Push slots. Parameter IDs are frozen: never rename them after release.

## Build (Windows, Visual Studio 2022 + CMake)

```
cmake -S plugins/bloom-verb -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target BloomVerb_VST3
```
Copy `Bloom Verb.vst3` to `C:\Program Files\Common Files\VST3`, then in Live enable Preferences > Plug-ins > Use VST3 Plug-in System Folders and Rescan. Add `-DJUCE_DIR=<path>` to use a local JUCE checkout (default fetches 8.0.15). JUCE is AGPLv3 or commercial; check the licence tier before selling.

## Tests
`-DBLOOM_BUILD_TESTS=ON` builds `bloom_engine_test` (no JUCE): RT60 per mode, convolution against brute force, freeze stability, shimmer pitch content, CPU, and a random-automation stress run. CI also runs pluginval at strictness 5.

## Known limits
- Not yet listened to or loaded in Live; no audio hardware was available while building. Tuning by ear (gain staging, metallic ringing in Shimmer at small sizes) is the next step.
- Convolution does one large FFT per 512 samples; with very long IRs and buffers under 64 samples it can spike. Use IR Length to shorten.
- Stretch only applies to built-in IRs. Reverse mode wet signal starts one swell length after the sound by nature.
- Installer script and code signing are not included yet.
