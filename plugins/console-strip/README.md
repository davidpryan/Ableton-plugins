# Console Strip

A full channel strip on one insert (wave 2, product 54): gate/expander, a four-band British console EQ with filters, a passive Pultec-style program EQ, a three-model compressor and 4x oversampled drive. JUCE 8, VST3 and AU (macOS), Windows installer. Zero latency.

**Signal flow:** input trim → drive (pre) → gate → British EQ → passive EQ → compressor → drive (post) → output. *Order* swaps the EQs and the compressor; *Drive* can sit before the gate or after the compressor. Every section has its own switch and crossfades in and out over 10 ms, so toggling never clicks.

| Section | What it does |
|---|---|
| Gate | Gate (with 4 dB hysteresis and hold) or 1:2 expander. Threshold, Range, Attack, Hold, Release, and a Key HPF so kick spill and rumble don't open it. Stereo-linked. |
| British EQ | 18 dB/oct high-pass, 12 dB/oct low-pass, LF and HF (shelf or bell), LMF and HMF bells with Q. **Brown** keeps Q constant with gentle shelves; **Black** narrows the bands as gain rises (proportional Q) and gives the shelves a small overshoot. |
| Passive EQ | Stepped low frequency (20/30/60/100 Hz) with separate Boost and Atten: the attenuation turns over higher and more gently than the boost, so using both gives the classic fat low end with a dip above it. High peak boost (3–16 kHz) with Bandwidth, high attenuation shelf (5/10/20 kHz), and a gentle tube make-up stage. |
| Compressor | **VCA** (clean feed-forward bus compressor, optional dual-stage Auto release), **FET** (very fast, adds odd harmonics as gain reduction grows), **Opto** (RMS detector, soft knee, two-stage release that slows after long compression). Threshold, Ratio (to 20:1), Attack, Release, Makeup, parallel Mix and side-chain HPF. Stereo-linked. |
| Drive | 4x oversampled (zero-latency polyphase IIR half-bands). **Console** (transformer: asymmetric, lows saturate first), **Tube** (asymmetric, even harmonics), **Tape** (soft, HF pre-emphasis). Level-matched so turning it up adds density, not just volume. |

The display shows the combined curve of both EQs, the compressor's transfer curve and IN / GATE / COMP / OUT meters. 35 factory presets (Utility, Vocals, Drums, Bass, Guitar and Keys, Bus, Character) plus user presets in `Documents/Console Strip/Presets`. The first eight parameters (comp threshold and ratio, the four EQ gains, drive, output) are the ones Live shows in Configure mode and on Push.

The analog models live in `Source/ConsoleEngine.h` (JUCE-free, header-only), ready to be shared with the Character and Compressor wave 2 upgrades.

## Build

```
cmake -S plugins/console-strip -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ConsoleStrip_VST3
```

Engine tests need no JUCE: `cmake -S plugins/console-strip -B build-tests -DCSTRIP_BUILD_TESTS=ON -DCSTRIP_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`. They check EQ curves (bands, filters, Brown vs Black, the passive boost/atten trick), compressor static curves and release for all three models, parallel mix, gate and expander depth, drive harmonics, half-band round-trip and image rejection, click-free bypass, mono and odd block sizes, extreme settings at 44.1–192 kHz, and that every preset is in range and renders finite audio.

`-DCSTRIP_BUILD_SCREENSHOT=ON` builds `ConsoleStripScreenshot`, which renders the editor to PNG (run it under `xvfb-run` on Linux).

The Windows installer script is `installer/ConsoleStrip.iss`. CI (`.github/workflows/console-strip.yml`) builds Windows and Linux with pluginval at strictness 5, builds the Windows installer, and builds an ad-hoc-signed universal macOS VST3 + AU with auval and a `.pkg`.

## Audio-thread rules

Parameter pointers are cached in the constructor, all DSP state is preallocated, and `processBlock` allocates nothing. EQ coefficients are recomputed every 32 samples from smoothed controls; gains are smoothed per sample.
