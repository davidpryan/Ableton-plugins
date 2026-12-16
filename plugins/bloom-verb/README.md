# Bloom Verb

A fourteen-engine reverb for Ableton Live (Windows VST3, macOS universal VST3 + AU, also builds as Standalone). Original code and design; the feature set follows the build plan's references (ValhallaShimmer, Blackhole, Ableton Hybrid Reverb, convolution reverbs).

| Mode | What it is |
|---|---|
| Shimmer | 8-line feedback delay network with two pitch-shifted voices inside the loop (default +12 / +7 semitones), tone filter, infinite freeze |
| Vintage | Dattorro-style plate topology; Plate, Chamber, Hall 70s, Hall 80s, plus an Age control (sample-rate and bit reduction, saturation) |
| Natural | Early-reflection pattern plus FDN tail; Room, Studio, Hall, Church; early level control |
| Space | Very long, heavily modulated FDN; Gravity (negative blooms in, positive collapses) and Kill |
| Convolution | Zero-latency partitioned convolver; 7 built-in generated IRs plus your own file (WAV/AIFF/FLAC/OGG), stretch and length |
| Reverse | Reverse swell, free-running or locked to host tempo and position, with swell shape and a reverb tail |

### Wave 2: the classics (second row of mode buttons)

| Mode | What it is | Own controls |
|---|---|---|
| Plate | Dense figure-eight plate tank with true-stereo input, two-band decay and thin plate lows | Brightness (Character) |
| Room | Shoebox image-source early reflections (orders 1 and 2, two mics) into a short FDN tail; Size sets the room dimensions | Walls (Character), Early Refl. |
| Chamber | Echo chamber: speaker colouring, heavy diffusion, early cluster and a mid-heavy FDN tail | Colour (Character), Early Refl. |
| Spring | 1 to 3 springs, each a stretched-allpass dispersion chain in a feedback loop, so echoes chirp like a real tank | Springs, Tension, Drip |
| Gated | Dense tail through a gate keyed by the input; Nonlinear (flat burst) and Reverse shapes | Shape, Gate Time, Threshold |
| 80s Digital | Tank running at ~22-24 kHz with band-limiting filters, random-walk chorus and selectable converter bits | Program (Hall, Plate, Room, Chorus Space), Bits (Age) |
| Huge Space | Two long modulated FDNs in series-parallel for enormous, slowly spreading tails; Gravity works here too | Spread (Character), Gravity, Kill |
| Auto-Swell | Volume-pedal swell on every new note (dry and/or reverb) into a lush hall | Rise, Sensitivity, Dry Swell |

Shared on every mode: Mix, Decay (0.1-60 s or Freeze), Size, Pre-Delay, **Bloom** (fades the reverb in after each new note), Diffusion, Mod Depth/Rate, Hi Damp, Bass Mult, Low/High Cut, Duck (optional sidechain input in Live), Width, Output, Kill.
104 factory presets (five per classic mode), user presets in `Documents/BloomVerb/Presets`, A/B compare, undo/redo, hover help on every control, resizable UI. Parameters are ordered so Mode, Mix, Decay, Size, Pre-Delay, Shimmer, Bloom, Freeze take Live's first eight Configure/Push slots. Parameter IDs are frozen: never rename them after release.

## Build (Windows, Visual Studio 2022 + CMake)

```
cmake -S plugins/bloom-verb -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target BloomVerb_VST3
```
Copy `Bloom Verb.vst3` to `C:\Program Files\Common Files\VST3`, then in Live enable Preferences > Plug-ins > Use VST3 Plug-in System Folders and Rescan. Add `-DJUCE_DIR=<path>` to use a local JUCE checkout (default fetches 8.0.15). JUCE is AGPLv3 or commercial; check the licence tier before selling.

## Build (macOS)

CI builds an unsigned universal (arm64 + x86_64) VST3 and AU and a `.pkg` installer (job `macos` in `.github/workflows/bloom-verb.yml`). Locally:
```
cmake -S plugins/bloom-verb -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --target BloomVerb_VST3 BloomVerb_AU
```
The build is ad-hoc signed only: on first use, right-click the `.pkg` and choose Open, or allow it in System Settings > Privacy & Security.

## Tests
`-DBLOOM_BUILD_TESTS=ON` builds `bloom_engine_test` (no JUCE): RT60 per mode, convolution against brute force, freeze stability, shimmer pitch content, CPU, kill in every mode, a random-automation stress run across all 14 modes, plus wave 2 checks (gate cuts after Gate Time and the reverse gate rises, Auto-Swell removes the attack, spring dispersion delays lows behind highs, 80s Digital is band-limited). CI also runs pluginval at strictness 5 on Windows, Linux and macOS, and auval on the AU.

## Known limits
- Not yet listened to or loaded in Live; no audio hardware was available while building. Tuning by ear (gain staging, metallic ringing in Shimmer at small sizes) is the next step.
- Convolution does one large FFT per 512 samples; with very long IRs and buffers under 64 samples it can spike. Use IR Length to shorten.
- Stretch only applies to built-in IRs. Reverse mode wet signal starts one swell length after the sound by nature.
- Code signing and notarisation are not included yet (Windows installer and macOS `.pkg` are unsigned).
- New modes were added to the end of the Mode list, so saved sets and presets load unchanged. Mode automation drawn in Live before this update is stored as a 0-1 value and will point at a different mode; redraw it if you automated Mode.
