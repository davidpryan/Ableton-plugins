# Tessera — wavetable synthesizer (VST3)

Tessera is the flagship wavetable synth in this repo: a Serum/Vital-class instrument with modular
drag-and-drop modulation, three oscillator engines, two multimode filters and an 11-slot effects rack.
It targets Ableton Live on Windows (VST3), and also builds on Linux for testing.

![Synth page](docs/synth-lfo.png)

## Features

| Area | What you get |
|---|---|
| Oscillators | 3 oscillators (A/B/C). Each one is Wavetable, Sample or Granular. Up to 16-voice unison with detune, blend and stereo width. Octave/semi/fine, phase and random phase, per-osc filter routing |
| Wavetables | 37 procedurally generated factory tables (analog, harmonic, FM, digital, vocal, spectral, organic, bass). Import any .wav (Serum/Vital-style 2048-sample frames or auto pitch-detected single cycles), formula generator (`sin(2*pi*x)*(1-y) + saw(x)*y`), export to .wav. Band-limited mip-maps, so no aliasing at high notes |
| Warp | Two warp slots per oscillator, 16 modes: Sync, Window Sync, Bend +/-/±, PWM, Asym, Flip, Mirror, Squeeze, Quantize, FM, AM, Ring Mod (from any other osc, sub or noise), Phase Distortion |
| Sub and noise | Sub oscillator (6 shapes, polyBLEP), noise with 8 types (white, pink, brown, blue, crackle, digital, vinyl, wind) |
| Filters | 2 filters, serial or parallel, 18 types: SVF LP/HP/BP 12/24, notch, peak, ladder LP/HP, diode LP, LP→BP→HP morph, formant (vowel morph), comb ±, phaser, dirty LP/HP. Drive, key tracking, mix, pan, level |
| Modulation | 4 envelopes (AHDSR with curves), 8 drawable LFOs (breakpoints with bendable segments, retrigger / free / one-shot envelope mode, tempo sync, delay, rise, smooth, S&H and smooth random), 8 macros, velocity, note, mod wheel, pitch bend, aftertouch, MPE slide/pressure, random, alternate, expression, sustain. 64-slot matrix with aux source, bipolar and curve. Drag any source onto any knob |
| Effects | Reorderable rack: Hyper/Dimension, Distortion (10 modes, 4x oversampled), Flanger, Phaser, Chorus, Delay (stereo/ping-pong/mono, synced), Compressor (single or OTT-style 3-band up/down), Reverb (FDN, freeze), EQ, Filter, Lo-Fi |
| Performance | Up to 32 voices, mono/legato, glide with curve, MPE, arpeggiator (8 modes, swing, latch, accent), analog drift |
| Presets | 109 factory presets in 12 categories, preset browser with search/favourites, A/B compare, undo/redo. User presets are plain files in `Documents/Tessera/Presets` |
| UI | Scalable 65–200 %, oscilloscope and meters, live modulation rings, help text on every control ("?" button or right-click → Explain this control) |

## Build on Windows

1. Install Visual Studio 2022 (Desktop development with C++) and CMake 3.22+.
2. From this folder:
   ```
   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release --target Tessera_VST3
   ```
   JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_DIR=C:\path\to\JUCE`).
3. Copy `build\Tessera_artefacts\Release\VST3\Tessera.vst3` to `C:\Program Files\Common Files\VST3`.
4. In Live: Preferences → Plug-ins → turn on "Use VST3 Plug-in System Folders" → Rescan. Tessera appears under Plug-ins → Hearth Audio.

CI (`.github/workflows/wavetable-flagship.yml`) builds the VST3 on Windows, runs the offline tests and pluginval, and uploads `Tessera.vst3` as a downloadable artifact on every push.

## Tests

* `TesseraTests` renders the init patch and every factory preset offline at 44.1/48/96 kHz and several buffer sizes, checks levels, NaNs, release silence, state round-trips and CPU (`--presets` also writes WAVs to `/tmp/tessera-test-out`).
* pluginval strictness 8 passes.
* `TesseraScreenshot` (Linux: `xvfb-run -a ...`) renders every editor page to PNG.

## Layout

```
Source/params     parameter table (ParamList.def — IDs are frozen once released)
Source/dsp        wavetables, oscillators, filters, envelopes, LFOs, mod matrix, voices, arp, engine
Source/dsp/fx     effects rack
Source/presets    preset manager, builder and the factory library
Source/ui         look and feel, widgets, pages, dialogs, help text
Tests             offline test harness and screenshot tool
```

Tessera is an original design: it matches the feature set of popular wavetable synths, but no code, artwork, preset or wavetable is copied from them.
