# Compressor

A dynamics suite for Ableton Live (VST3, Windows) built with JUCE. It covers the plan's product 21: a multi-mode
compressor (clean, opto, bus and more), a multiband compressor/expander, a transient shaper and a clipper, in one
plug-in with one preset system. Version 1.1.0 (wave 2, product 53) adds four compressor models: **FET** (1176-style),
**Vari-Mu**, **OTT** upward/downward and **Drum Punch**.

The signal chain is fixed and every section has its own on/off switch:

```
Input -> Transient shaper -> Compressor -> Multiband -> Clipper -> Output -> Mix
```

## Compressor

Eight styles share one engine:

| Style | Character |
| --- | --- |
| Clean | Transparent feed-forward compressor, hybrid peak/RMS detector. |
| Classic | Feedback-style detection with tube-flavoured saturation. |
| Opto | A CLA-2A style leveler (see below). |
| Vocal | Program-dependent release, wide knee, gentle ratio. |
| Mastering | Slow RMS detection, wide knee, links the channels at 90% or more. |
| Bus | An SSL-style VCA bus compressor (see below). |
| Punch | Slow attack lets transients through, quicker release. |
| Pumping | Fast, exaggerated recovery for rhythmic movement. |

Controls: threshold, ratio (1:1 to infinity:1), knee, attack, release, **Auto Release**, gain with **Auto Gain**, parallel
**Comp Mix**, **Range** (cap on gain reduction), **Lookahead** (0 to 20 ms, reported to the host as latency), stereo
**Link**, style **Character** (saturation amount), and a **Detector** choice (Auto, Peak, RMS).

**Sidechain**: high-pass and low-pass filters on the detector, a **Listen** switch, and an **external sidechain input**
(route any track into the plug-in's sidechain in Live). The threshold line in the level display can be dragged.

**Opto mode** (CLA-2A model): *Peak Reduction*, *Gain*, a *Compress/Limit* switch (about 3:1 vs 12:1), program-dependent
two-stage release that slows down the longer and harder it compresses, an optional *Noise* switch, and an analog needle meter.

**Bus mode** (SSL G-series model): stepped ratio (2:1, 4:1, 10:1), attack (0.1, 0.3, 1, 3, 10, 30 ms), release
(0.1, 0.3, 0.6, 1.2 s or Auto), threshold, make-up gain, a sidechain high-pass (never below 60 Hz in this mode) and an analog needle meter.

## Compressor models (1.1.0)

The **Style** menu has two sections: the eight styles above, and four models that are separate engines with their own
controls. Picking a model sets the `Model` parameter; picking a style sets `Model` back to *Style*. Comp Mix, Link,
Range and the sidechain filters, external sidechain and Listen work in every model except OTT. The models add no latency.

| Model | What it does |
| --- | --- |
| FET | 1176-style. **Input** drives a fixed threshold (level compensated, so **Output** is make-up gain). **Attack** 1 to 7 (800 us to 20 us) and **Release** 1 to 7 (1.1 s to 50 ms) run the "wrong" way like the original knobs, with a slightly program-dependent release. **Ratio** buttons 4, 8, 12, 20 and **All** (all-buttons-in: over-compression so loud peaks come out quieter, a spikier attack and more grit). **Character** sets the FET distortion, which grows with gain reduction. Needle meter. |
| Vari-Mu | Tube remote-cutoff curve: the ratio rises with level (about 1.2:1 at the threshold, 2.3:1 at +10 dB, 4:1 at +20 dB, heading toward 6.7:1). **Threshold**, **Output**, **Time** 1 to 6 (0.3 s, 0.8 s, 2 s, 5 s release; 5 and 6 are program-dependent up to 10 s and 25 s) and **Tube Drive** (even-harmonic colour that grows with gain reduction). Needle meter. |
| OTT | Three-band upward and downward compression. **Depth** (blend from none to full), **Time** (scales attack and release, lower is faster), **Upward** and **Downward** amounts, **In/Out gain**, **Low/Mid/High** band gains (default +6/+4/+6 dB) and the two crossovers (88 Hz and 2.5 kHz by default). Downward is about 66:1 above -30 dB, upward 1:3 below -40 dB (capped at +24 dB and never lifting the noise floor). Depth blends inside the crossover, so wet and dry never comb-filter. Three centre-zero band meters. |
| Drum Punch | Uses the normal Threshold, Ratio, Knee, Attack, Release, Gain and Auto Gain controls, plus **Punch** (lifts the attack of each hit through the compressor), **Body** (lifts or cuts the ring after each hit) and **Crush** (blends in a heavily squashed parallel copy, New York style). |

Screenshots: [FET](docs/fet.png), [Vari-Mu](docs/vari-mu.png), [OTT](docs/ott.png), [Drum Punch](docs/drum-punch.png).

## Multiband

2 to 8 bands, Linkwitz-Riley 24 dB/oct crossovers that stay phase-aligned (the band sum is flat to within 0.01 dB).
Drag the crossover lines in the spectrum display; drag a band's threshold dot to set it. Each band has:

- **Mode**: *Compress*, *Expand* (downward expander) or *Upward* (lifts quiet material, never lifts the noise floor)
- threshold, ratio, attack, release, gain, range (cap on gain change)
- **Solo**, **Bypass** and **Ext. Sidechain** (the band is driven by the same band of the sidechain input)

A shared knee control applies to all bands. **Phase** can be *Minimum* (classic crossover network) or *Dynamic*: the crossover phase shift only applies to the gain *change* (output = input + sum of band gain changes), so with every band at unity gain the multiband is a bit-exact pass-through and phase distortion grows only as much as the bands work. It needs no extra latency. Solo always uses the crossover bands. Per-band meters show gain change and level over a live spectrum.

## Transient shaper

Attack and sustain from -100% to +100%, a speed control (fast for drums, slow for sustained sounds), an output gain and an
**external sidechain** option. Detection compares a fast and a slow envelope, so it responds to the shape of the sound rather
than its level, and the sustain boost fades out below the noise floor.

## Clipper

Six curves: **Hard**, **Soft** (tanh), **Cubic**, **Tube** and **Diode** (asymmetric, DC-blocked) and **Fold**. Drive, ceiling,
a softness blend between a hard clip and the chosen curve, parallel **Clip Mix**, and **oversampling** (off, 2x, 4x, 8x) with a
49-tap half-band filter. In the tests 4x oversampling lowers aliasing by more than 15 dB. A transfer curve and a clip-amount trace
show what the clipper is doing.

## Global

Input and output gain, a master **Mix**, **Mid/Side** processing for the whole chain, bypass (latency stays compensated),
level meters, A/B compare with copy, undo/redo, and tooltips on every control. Dry paths are delay-compensated, so the mix controls
never comb-filter. Lookahead and oversampling add latency that the plug-in reports to Live.

## Presets

73 factory presets in categories (Drums, Vocals, Bass, Bus, Master, Multiband, Transient, Clipper, Creative, FET, Vari-Mu, OTT,
Drum Punch) plus user presets.
User presets are saved as `.cmpreset` files in `Documents/Compressor/Presets`.

The first parameters (Threshold, Ratio, Attack, Release, Gain, Knee, Style, Compressor On) are the ones Live shows first in
Configure mode and on Push. The 1.1.0 parameters are appended after the existing ones, so sessions, presets and
automation from 1.0.0 load unchanged (Model defaults to *Style*).

## Building

```
cmake -S plugins/compressor -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Compressor_VST3
```

The engine (`Source/DSP/Engine.cpp`) has no JUCE dependency, so its tests build on their own:

```
cmake -S plugins/compressor -B build-tests -DCOMP_BUILD_TESTS=ON -DCOMP_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

The tests cover the gain computer and timing, lookahead latency and alignment, all eight styles, the bus and opto behaviour,
the multiband network (flatness for every band count, band isolation, expand/upward, solo, sidechain), the transient shaper, every clipper
curve at every oversampling setting, M/S and bypass transparency, block-size independence and random-parameter fuzzing.
The 1.1.0 tests cover each model: FET ratios, input drive, attack and release ordering, all-buttons over-compression and
harmonics; the vari-mu rising ratio, threshold and time constants; OTT upward and downward action, Depth 0 flatness and
band gains; Drum Punch punch, body and crush; and block-size independence for every model.

`-DCOMP_BUILD_SCREENSHOT=ON` builds `CompressorScreenshot`, which renders the editor for each model to PNG (run it under `xvfb-run` on Linux).

CI (`.github/workflows/compressor.yml`) runs the engine tests, builds the VST3 on Windows and Linux, runs pluginval at strictness 5 and uploads the VST3.

## Installer

Build the plug-in in Release, then compile `installer/Compressor.iss` with Inno Setup. It installs to `C:\Program Files\Common Files\VST3`.
