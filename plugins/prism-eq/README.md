# Prism EQ

An analyzer EQ for Ableton Live (VST3, Windows) built with JUCE. It covers the plan's product 20: the feature set of
Pro-Q 4 (24-band analyzer EQ with dynamic and spectral bands, three phase modes, mid/side, EQ match, instance list),
Trackspacer (32-band sidechain ducking) and smart:EQ (profile-based suggested curves with group unmasking) in one plug-in.

## EQ

- **24 bands.** Shapes: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf, Flat Tilt, All Pass.
  Cut slopes: 6, 12, 18, 24, 36, 48, 72, 96 dB/oct and Brickwall (true brickwall in linear phase mode, 96 dB/oct in the IIR modes). Q range 0.025 to 40, frequency 10 Hz to 30 kHz, gain +/- 30 dB.
- **Stereo placement per band:** Stereo, Left, Right, Mid, Side.
- **Phase modes**
  - *Zero Latency*: minimum-phase biquads (double precision).
  - *Natural Phase*: the same filters run at 2x with a 95-tap half-band oversampler, so high-frequency bells and shelves follow the analog prototype instead of being cramped at Nyquist (latency 47 samples; skipped at 96 kHz and above where it is not needed).
  - *Linear Phase* Low / Medium / High / Max (2048 / 4096 / 8192 / 16384 taps): zero-phase FIR designed from the analog responses, partitioned convolution in the mid/side domain, kernels built on a worker thread and cross-faded. Latency is reported to the host.
- **EQ Gain Scale**, **Output gain**, **Auto gain** (weighted loudness estimate), **Bypass** (latency-compensated, cross-faded) and **Band solo** (listen to the band-pass of a band).
- **Dynamic bands.** Each band can move its gain by a *Range* (+/- 30 dB) when its band-pass detector goes above (or below) a *Threshold*, with Attack and Release. Optional *Auto threshold* (follows the long-term level) and *External sidechain* trigger. In linear phase mode the detector runs ahead of the delayed audio, and the kernel is refreshed about every 256 samples while a band moves.
- **Spectral bands.** A STFT stage (2048 FFT, 75 % overlap) compresses only the bins inside the band's bell that exceed the threshold, so it tames resonances and harshness without ducking the whole band. It adds 2048 samples of latency while at least one spectral band (or the spacer) is on.

## Analyzer and graph

Pre, Post, Pre + Post or Sidechain spectrum with four resolutions (2048 to 16384 FFT), four speeds, 0 / 3 / 4.5 / 6 dB per octave tilt, 60 / 90 / 120 dB range, freeze, piano keyboard strip, note names, EQ range +/- 3, 6, 12 or 30 dB.

- Double-click an empty spot to add a band; double-click a node (or press Delete) to remove it.
- Drag to set frequency and gain (Shift for fine). Cuts and band-pass nodes use vertical drag for Q. Alt-drag or the mouse wheel changes Q.
- Ctrl/Cmd-click an empty spot to *grab* the nearest spectrum peak and create a band there.
- Right-click a node for shape, slope, stereo placement, dynamics, solo and delete; right-click empty space to add a band of a chosen shape.
- Dynamic bands show a ghost node for the static gain and the live moving node.
- Undo / Redo (also for graph edits), A/B compare with copy, 59 factory presets plus user presets (`Documents/Prism EQ/Presets/*.peqpreset`).

## Smart EQ (smart:EQ parity)

Pick a **profile** (Full Mix, Lead Vocal, Backing Vocal, Kick, Snare, Hi-Hats / Cymbals, Drum Bus, Bass, Electric Guitar, Acoustic Guitar, Piano / Keys, Synth Lead, Pad / Strings, Master) and a **genre** bias
(Neutral, Pop, Rock, Hip-Hop, Electronic, Jazz / Acoustic, Lo-Fi / Vintage), press **Learn**, play the audio, press **Stop**.
The long-term 1/6-octave spectrum is compared with the profile target and turned into a limited, smoothed correction curve that is fitted with 16 fixed bells (no extra latency). *Curve Amount* scales it (0 to 150 %).
**Suggest bands** writes up to six editable bands (plus a low cut if there is sub rumble) into free slots.
**Group mode:** instances in the same Group number are masking-aware. Each instance ducks the regions where a higher-priority instance is relatively stronger (*Unmask* sets the strength; Priority 1 to 5).

The "AI" is a transparent statistical target comparison, not a neural network, and the targets are heuristic: treat the result as a starting point.

## EQ Match

Capture the **source** and a **reference** (from the plug-in input, or from the sidechain input), turn on **EQ Match** and a 20-band curve (fitted by least squares) moves the source toward the reference. *Smoothing* and *Amount* shape it; **Bake to bands** converts it to regular bands.

## Spacer (Trackspacer parity)

Route another track into the plug-in's sidechain input. The sidechain is split into 32 log-spaced bands; the main signal is ducked in the bands where the sidechain has energy.
Controls: Amount, Depth (max dB), Threshold and Range (how loud the sidechain must be in a band), Attack, Release, sidechain Low/High cut, *Duck* target (Stereo / Mid / Side), sidechain mode (Stereo / Mid / Side) and a draggable per-band amount shape with live gain-reduction display.

## Instance list

Every Prism EQ in the same host process is listed. Click one to overlay its spectrum on the graph. *Collision detection* shades frequency regions where this track and others are all loud. Instances can be named, grouped and prioritised.
(Hosts that sandbox each plug-in in its own process, or run tracks in separate processes, will show an empty list.)

## Latency

Zero Latency: 0 samples. Natural Phase: 47. Linear Phase: 256 + taps / 2 (1280, 2304, 4352 or 8448). Add 2048 when spectral bands or the spacer are on. The reported latency updates automatically.

## Parameters

About 430 automatable parameters (15 per band, plus global, smart, match and spacer). The first eight (Output, Gain Scale, Phase Mode, Auto Gain, Band 1 Gain / Frequency / Q, Spacer Amount) are what Live shows first in Configure mode and on Push.
Learned smart / match data, the instance name and analyzer settings are saved with the project.

## Building

```
cmake -S plugins/prism-eq -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PrismEQ_VST3
```

The whole DSP engine (`Source/DSP`) has no JUCE dependency, so its tests build on their own:

```
cmake -S plugins/prism-eq -B build-tests -DPEQ_BUILD_TESTS=ON -DPEQ_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

The tests check filter responses for every shape, slopes, the 2x natural path against the analog bell, linear-phase symmetry / latency / magnitude, brickwall, mid/side and left/right placement, dynamic and spectral behaviour, the spacer, perfect reconstruction of the STFT stage, smart / match / suggestion / bank-fit maths, the analyzer calibration and a stress run with every band type and phase mode (no NaNs).

CI (`.github/workflows/prism-eq.yml`) runs the engine tests, builds the VST3 on Windows and Linux, runs pluginval at strictness 5, builds the Windows installer and uploads the artifacts.

## Installer

Build the plug-in in Release, then compile `installer/PrismEQ.iss` with Inno Setup (`ISCC /DVstSource="<path>\Prism EQ.vst3" PrismEQ.iss`). It installs to `C:\Program Files\Common Files\VST3`.
