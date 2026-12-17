# FX X-Ray

A before/after analyzer for Ableton Live (VST3 and AU, built with JUCE). It is product 75 in the wave 2 build order and covers the Learning-list needs L11, L12, L13, L14, L30 and L43:
see what an effect (or a whole chain) really did to the spectrum, phase, stereo image, transients and level, with plain-language findings and a tempo-based time calculator.
The plug-in passes audio through untouched (apart from the optional Level Match and Trim).

## Getting a Before and an After

- **Sidechain (live pair).** Put FX X-Ray after the effect or chain. Enable its sidechain input and send the pre-FX signal to it (in Live: the track's input, or a send/return of the dry source, via the device's *Audio From* chooser). The main input is After, the sidechain is Before.
- **Snapshot (one instance).** Press **Capture** to freeze the current After as the Before reference, change the effect, and compare against the frozen reference. Set *Before Source* to Snapshot.

## Panels

| Panel | What it shows |
| --- | --- |
| Spectrum | 96 log bands, 20 Hz to 20 kHz (8192-point FFT), Before in amber and After in teal. 0 dB is a full-scale sine. |
| After minus Before | Per-band difference, clipped to +/-12 dB. Teal means the effect added energy, amber means it removed it. |
| Phase and stereo | A goniometer (side across, mid up) per signal, a correlation bar from -1 to +1, side-energy percentage and left/right balance. Negative correlation turns the bar red: the sound will cancel in mono. |
| Transients | *Punch* is the average of fast envelope minus slow envelope in dB (how much of the signal is attack). *Crest* is peak minus RMS. |
| Gain staging | Peak and 300 ms RMS for both signals, a Healthy / Quiet / Hot / Clipping flag, a marker at the -18 dBFS RMS reference and the trim needed to reach it. |
| What changed | Up to five plain-language findings: loudness difference, low/mid/high balance relative to the level change, phase warnings, width, transients, crest factor and headroom. |
| Time calculator | Straight, dotted and triplet note lengths from 1/1 to 1/64 in ms and Hz, plus reverb pre-delay and decay suggestions. Follows the host tempo, or turn off *Host tempo* and set BPM by hand. |

## Controls

| Control | What it does |
| --- | --- |
| Before Source | Sidechain (live) or Snapshot (frozen with Capture). |
| Capture | Stores the current After analysis as the snapshot Before. |
| Hear | Which signal goes to the output: After (default) or Before (needs the live sidechain). |
| Level Match | Matches the monitored signal's loudness to the other one (max +/-12 dB, slow 0.8 s smoothing), so a louder result does not win the A/B by default. |
| Trim | Output trim, -12 to +12 dB. |
| Freeze | Holds the displays so you can read them. |
| Host tempo / Tempo | Tempo used by the time calculator. |
| Bypass | Plain pass-through. |

## Build

```
cmake -S plugins/fx-x-ray -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FXXRay_VST3
```

The JUCE-free analysis engine (`Source/XRay.h`) has its own tests: configure with `-DFXXRAY_BUILD_TESTS=ON -DFXXRAY_TESTS_ONLY=ON`.
CI builds the VST3 on Windows and Linux with pluginval; the Mac AU/VST3 comes from the shared `macos.yml`.
`-DFXXRAY_BUILD_SCREENSHOT=ON` builds a tool that renders the editor to PNG.
