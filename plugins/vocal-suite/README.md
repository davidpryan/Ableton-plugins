# Vocal Suite

An all-in-one vocal channel strip for Ableton Live (VST3, Windows x64): pitch correction, harmonies and doubles,
a close-mic vocal chain, and delay and plate space, with its own engine, look and 52 factory presets (wave 2 adds a vocal rider, a MIDI chord harmony engine, and ad-lib and sheen chains). It covers the
ground of Auto-Tune-style correction (key and scale, retune speed, flex-tune, MIDI targets and MIDI harmony),
Nectar-style harmony, doubler and chain modules, and a CLA-2A-style opto leveler, in one plug-in.

![Vocal Suite editor](docs/screenshot.png)

## Signal flow

```
in -> input trim -> TUNE (pitch correction + up to 4 harmony voices: scale steps or MIDI chord)
   -> low cut -> VOCAL RIDER -> opto compressor -> de-esser -> warmth (tape) -> mud cut / presence / air EQ
   -> SHEEN -> doubler (2 drifting doubles) + AD-LIB bus (filter, grit, throws, width, duck)
   + ping-pong delay + plate reverb (ducked; the ad-lib bus feeds it too)
   -> output -> dry/wet mix (dry is latency-matched)
```

## Features

| Section | What you get |
|---|---|
| Tune | Key (12) and Scale (11), **Retune Speed** (0 to 400 ms), **Amount**, **Flex-Tune** (leave notes within N cents alone), **Formant** shift (±12 st, independent of pitch), voice **Range** and **Sensitivity**. **MIDI** mode follows notes sent to the plug-in (with Latch); held chords drive the harmonies like Auto-Tune's real-time MIDI harmony. Live detected and target note display with a cents needle |
| Halo | Two diatonic **harmony** voices (interval in scale steps, level), **Humanize** drift, **Width**; two detuned, drifting **doubles** with Spread and Drift |
| Voice chain | Input trim, Low Cut (24 dB/oct-class, 20 to 400 Hz), **opto compressor** (peak reduction, program-dependent release, Compress/Limit, gain, gain-reduction meter), split-band **de-esser** with frequency, **Warmth** tape saturation (anti-aliased), Mud Cut, Presence, Air |
| Space | Tempo-synced ping-pong **delay** (1/16, 1/8, dotted 1/8, 1/4) with feedback, Dattorro-style **plate reverb** with decay, pre-delay and ducking |
| Vocal rider (new) | Slow, transparent level riding **before** the compressor: **Target** level, **Range** (max lift or cut, 0 to 15 dB), **Speed** (about 450 ms down to 45 ms), and a **Gate** that freezes the ride on breaths and room noise. A centre-zero RIDE meter shows the current lift or cut |
| MIDI harmony (new) | **Harmony Source: MIDI Chord** makes up to four harmony voices sing the chord you send to the plug-in. **Voicing**: Above, Below, Spread (alternating) or Closest. Chord tones are chosen around the sung note, with hysteresis so vibrato never makes a voice jump. Voices 1 and 2 use the Halo levels, voices 3 and 4 have **Level 3 / Level 4**. **MIDI Latch** keeps the chord after release. With no chord held the chord voices are silent. The chord is shown in the card |
| Ad-lib chain (new) | A parallel bus: **Style** (Phone, Radio, Bright, Dark), **Tone**, **Grit** saturation, a tempo-synced ping-pong **Throw** with **Repeats**, stereo **Width** and **Duck** (the bus drops while the lead sings, so throws bloom in the gaps). It feeds the plate, so ad-libs share the lead's space |
| Sheen chain (new) | Top-end polish above **From** (2 to 12 kHz): harmonic excitation of the high band plus a slowly moving, widened **Shimmer** |
| Workflow | 52 factory presets in 10 banks (Close, Pop Polish, Doubles and Stacks, Dream and Space, Correction, Creative, Rider, MIDI Harmony, Ad-lib, Sheen), user presets as files, undo/redo, resizable UI, **Explain footer**: hover any control for a plain-English description |

Latency is fixed (about 44 ms at every sample rate) and reported to Live, so delay compensation keeps it in time.
The first 8 parameters (Retune, Compress, De-ess, Warmth, Air, Double, Plate, Mix) are the ones Push and Configure show first.

## Using it in Live

1. Install (below), then in Live turn on **Preferences > Plug-ins > Use VST3 Plug-in System Folders** and press **Rescan**.
2. Drop **Vocal Suite** on a vocal audio track and pick a preset. Tune is off by default; turn it on, then set the song's Key and Scale.
3. For MIDI-driven tuning or harmony: set **Tune Mode** to MIDI, create a MIDI track, set its **MIDI To** to the vocal track and choose *Vocal Suite*, then play notes.
4. Typical flow: aim for a few dB of Compress gain reduction on loud words, raise De-ess until S sounds relax, then add Warmth, Air and Plate to taste.

## Building

Requirements: Visual Studio 2022 or newer (Desktop C++ workload) and CMake 3.22+. JUCE 8 is downloaded by CMake.

```powershell
cd plugins\vocal-suite
cmake -S . -B build -A x64
cmake --build build --config Release --target VocalSuite_VST3
```

The plug-in lands in `build\VocalSuite_artefacts\Release\VST3\Vocal Suite.vst3`. `installer\VocalSuite.iss` builds an Inno Setup installer
(compile after the Release build). CI (`.github/workflows/vocal-suite.yml`) builds on Windows, runs the DSP tests and pluginval at
strictness 10, builds the installer and uploads the VST3 and installer as artifacts.

DSP tests only (any OS, no JUCE): `cmake -S . -B build -DVS_BUILD_PLUGIN=OFF && cmake --build build && ctest --test-dir build`.

## How it works

- **Pitch engine** (`Source/dsp/PitchEngine.*`, `PitchTracker.*`): YIN pitch tracking with pYIN-style candidate selection, then TD-PSOLA resynthesis. The lead voice is moved toward the nearest scale note with a one-pole retune filter, scaled by Amount and gated by Flex-Tune; harmony voices are further PSOLA voices at scale-step offsets with independent drift and pan. Formant shifts by warping each grain, so it is independent of pitch. This is the Ghost Voice engine, with the correction controls added.
- **Voice chain** (`Source/dsp/Chain.h`): RBJ biquads, a soft-knee opto-style compressor with two-stage release, a split-band de-esser that subtracts the detected sibilance band, first-order antiderivative-antialiased tanh saturation, a cubic-interpolated doubler with random-walk drift, a Dattorro plate, and a feedback-filtered ping-pong delay.
- **Wave 2** (`Source/dsp/Rider.h`, `AdlibSheen.h`, chord code in `PitchEngine.cpp`): the rider is a feed-forward energy detector (about 100 ms window) driving a clamped, asymmetric-slew gain in dB ahead of the compressor. MIDI chord harmony reuses the PSOLA voices (voices 3 and 4, then the two octave voices) and picks chord tones around the lead per the chosen voicing. The ad-lib chain is a band/high/low-pass, ADAA-tanh grit, the ping-pong delay and a doubler for width, ducked by a lead envelope; the sheen chain high-passes, excites with ADAA tanh and adds a two-voice modulated short-delay shimmer. All new parameters are appended after Output, so existing automation and presets load unchanged.
- **`Source/dsp/SuiteEngine.*`** wires it together and keeps the dry path aligned to the engine latency.

`tests/EngineTests.cpp` checks the DSP offline (no JUCE): exact latency, snap/amount/flex/retune behavior, MIDI targeting, harmony and doubler behavior, the vocal rider (gap narrowing, range, gate, transparent when off), MIDI chord harmony (voicings, latch, release), ad-lib and sheen chains, compressor, de-esser, EQ, warmth harmonics and DC, plate and delay timing, and stability under random parameter changes at 44.1, 48 and 96 kHz with block sizes 1 to 2048.

## Source layout

```
Source/Parameters.*        parameter IDs (never rename after release), help text
Source/PluginProcessor.*   host glue, MIDI, state
Source/PluginEditor.*      UI (single scaled layout, preset bar, explain footer)
Source/PresetManager.*     factory + user presets
Source/FactoryPresets.h    the 52 factory presets
Source/dsp/                JUCE-free DSP
tests/EngineTests.cpp      offline DSP tests
installer/VocalSuite.iss   Inno Setup script
```
