# Tessera — wavetable synthesizer (VST3)

Tessera is the flagship wavetable synth in this repo: a Serum/Vital-class instrument with modular
drag-and-drop modulation, three oscillator engines, two multimode filters and an 11-slot effects rack.
It targets Ableton Live on Windows (VST3), and also builds on Linux for testing.

![Synth page](docs/synth-lfo.png)

![Spectral warp and growl macros](docs/growl-macros.png)

## Features

| Area | What you get |
|---|---|
| Oscillators | 3 oscillators (A/B/C). Each one is Wavetable, Sample or Granular. Up to 16-voice unison with detune, blend and stereo width. Octave/semi/fine, phase and random phase, per-osc filter routing |
| Wavetables | 37 procedurally generated factory tables (analog, harmonic, FM, digital, vocal, spectral, organic, bass). Import any .wav (Serum/Vital-style 2048-sample frames or auto pitch-detected single cycles), formula generator (`sin(2*pi*x)*(1-y) + saw(x)*y`), export to .wav. Band-limited mip-maps, so no aliasing at high notes |
| Warp | Two warp slots per oscillator, 26 modes. Phase warps: Sync, Window Sync, Bend +/-/±, PWM, Asym, Flip, Mirror, Squeeze, Quantize, FM, AM, Ring Mod (from any other osc, sub or noise), Phase Distortion. **Spectral warps (new in 1.1):** Harm Stretch, Harm Shift, Spec Smear, Spec Dark, Spec Bright, Spec Comb, Odd Harmonics, Even Harmonics, Phase Scatter, Spec Fold. They reshape the harmonics of the wavetable frame (up to 511 partials, band-limited per note) and can be combined with each other and with the phase warps |
| Sub and noise | Sub oscillator (6 shapes, polyBLEP), noise with 8 types (white, pink, brown, blue, crackle, digital, vinyl, wind) |
| Filters | 2 filters, serial or parallel, 18 types: SVF LP/HP/BP 12/24, notch, peak, ladder LP/HP, diode LP, LP→BP→HP morph, formant (vowel morph), comb ±, phaser, dirty LP/HP. Drive, key tracking, mix, pan, level |
| Modulation | 4 envelopes (AHDSR with curves), 8 drawable LFOs (breakpoints with bendable segments, retrigger / free / one-shot envelope mode, tempo sync, delay, rise, smooth, S&H and smooth random), 8 macros, velocity, note, mod wheel, pitch bend, aftertouch, MPE slide/pressure, random, alternate, expression, sustain, and six new sources in 1.1: Random 2, Random 3, Lift (release velocity), Gate, Voice Age and Wander (smooth random drift). 64-slot matrix with aux source, bipolar and curve. Drag any source onto any knob |
| Effects | Reorderable rack: Hyper/Dimension, Distortion (10 modes, 4x oversampled), Flanger, Phaser, Chorus, Delay (stereo/ping-pong/mono, synced), Compressor (single or OTT-style 3-band up/down), Reverb (FDN, freeze), EQ, Filter, Lo-Fi |
| Performance | Up to 32 voices, mono/legato, glide with curve, MPE, arpeggiator (8 modes, swing, latch, accent), analog drift |
| Growl macros | The **GROWL** button on the Macros tab assigns one of six growl styles (Spectral Growl, Formant Snarl, Screamer, Hollow Rattle, Wobble Speed, Fold Fury) to any macro. Each wires the macro to a spectral warp, wavetable position, filter morph/resonance, distortion drive or LFO speed in one step, and names the macro |
| Presets | 119 factory presets in 12 categories (10 new growl and spectral presets), preset browser with search/favourites, A/B compare, undo/redo. User presets are plain files in `Documents/Tessera/Presets` |
| UI | Scalable 65–200 %, oscilloscope and meters, live modulation rings, help text on every control ("?" button or right-click → Explain this control) |

## Build on Windows

1. Install Visual Studio 2022 or newer (Desktop development with C++) and CMake 3.22+.
2. From this folder:
   ```
   cmake -S . -B build -A x64
   cmake --build build --config Release --target Tessera_VST3
   ```
   JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_DIR=C:\path\to\JUCE`).
3. Copy `build\Tessera_artefacts\Release\VST3\Tessera.vst3` to `C:\Program Files\Common Files\VST3`.
4. In Live: Preferences → Plug-ins → turn on "Use VST3 Plug-in System Folders" → Rescan. Tessera appears under Plug-ins → Hearth Audio.

CI (`.github/workflows/wavetable-flagship.yml`) builds the VST3 on Windows, runs the offline tests and pluginval, and uploads `Tessera.vst3` as a downloadable artifact on every push.

## Tests

* `TesseraTests` renders the init patch and every factory preset offline at 44.1/48/96 kHz and several buffer sizes, checks levels, NaNs, release silence, state round-trips and CPU (`--presets` also writes WAVs to `/tmp/tessera-test-out`).
* Wave 2 checks: spectral analysis/synthesis round trip, all 10 spectral warps (finite, bounded, audible, block-size independent, unison at 96 kHz), the six new mod sources, and every growl style at full macro.
* pluginval strictness 8 passes.
* `TesseraScreenshot` (Linux: `xvfb-run -a ...`) renders every editor page to PNG.

## Layout

```
Source/params     parameter table (ParamList.def — IDs are frozen once released)
Source/dsp        wavetables, oscillators, spectral warps (SpectralWarp.*), filters, envelopes, LFOs, mod matrix, voices, arp, engine
Source/dsp/fx     effects rack
Source/presets    preset manager, builder, growl macro styles and the factory library
Source/ui         look and feel, widgets, pages, dialogs, help text
Tests             offline test harness and screenshot tool
```

Tessera is an original design: it matches the feature set of popular wavetable synths, but no code, artwork, preset or wavetable is copied from them.
