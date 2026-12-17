# Harmonic Synth

An additive and resynthesis synth (wave 2, product 65): draw 64 partials by hand in two spectra and morph between them, or import a recording of a single note and play back its analysed harmonics over time. 16 voices, a spectral filter, per-partial damping, stretch for bells and pianos, and stereo partial spread. JUCE 8, VST3 and AU (macOS), Windows installer.

**Signal flow (per voice, every 32 samples):** spectrum A↔B (or the resynth table at the scan position) → partial count, brightness tilt, odd/even → spectral filter → frequency-dependent damping → anti-alias fade → 64 sine partials (rotating-phasor oscillators, each ramped to its new level across the block) → amp envelope → width → volume.

| Section | What it does |
|---|---|
| Partials | Tabs **A**, **B** and **Resynth**. Drag across the bars to draw (strokes are interpolated, right- or Alt-drag erases); dB or linear scale. **Load shape** (sine, saw, square, triangle, pulse, organ, hollow, bright, soft, strings, brass, four vowels, bell, comb, octaves, fifths), **Random**, **Smooth**, **Clear**, **A > B**, **Swap**. The other spectrum shows as ghost marks, and while notes play white dots show the newest voice's real partial levels (after tilt, filter and damping). |
| Resynth | **Import audio...** (WAV, AIFF, FLAC, Ogg, MP3) analyses a single note: silence is trimmed, the pitch found (YIN, then refined with a harmonic-sum search on a long window to better than 0.05%), and 64 harmonic levels measured in up to 32 frames across the sound. The table shows as a spectrogram with the live playhead; click a frame and use **Frame > A / B** to copy it into a spectrum and edit it by hand. |
| Spectrum | Morph (A→B, or the table start position in Resynth), Partials (1–64), Bright (±12 dB/oct, level-matched), Odd/Even, Stretch (partial n at n^(1+0.25·s): piano stretch to bells), Damping (higher partials decay faster, in proportion to frequency). |
| Spectral filter | Low pass and high pass (4-pole), band pass, and Comb (peaks at multiples of the cutoff), applied straight to the partial levels, so there's no phase smear and resonance rings individual partials. Mod-envelope amount, key track, velocity. |
| Envelopes | Amp ADSR with velocity, and a mod ADSR to Morph and to cutoff. |
| LFO | Sine, triangle, saw, square, S&H; free or synced to the host bar (4/1 to 1/16, triplets, dotted). To morph, cutoff, pitch. The mod wheel adds a 5.5 Hz vibrato. |
| Source | Draw A/B or Resynth; Scan speed (100% plays the table at the original speed, Manual holds the frame set by Morph), Loop; start phase (Aligned, Spread (Schroeder phases, which keep the peak level low), Random). |
| Voice | Poly (16 voices, click-free stealing), Mono, Legato; glide; Detune (each partial gets its own small random offset, for shimmer); Width (partials spread across the stereo field, fundamental centred); tune, fine, bend range; sustain pedal. |

The spectra and the table are saved with the session and in presets. 29 factory presets (Utility, Keys, Pads, Bells, Bass, Leads, Motion, Resynth); the resynth presets use procedural tables (pluck, swell, vowels, sweep, bell strike, breath), so they work without any samples. User presets go in `Documents/Harmonic Synth/Presets`. The first eight parameters (morph, cutoff, resonance, brightness, odd/even, stretch, damping, volume) are the ones Live shows in Configure mode and on Push.

## Build

```
cmake -S plugins/harmonic-synth -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target HarmonicSynth_VST3
```

Engine tests need no JUCE: `cmake -S plugins/harmonic-synth -B build-tests -DHARMSYNTH_BUILD_TESTS=ON -DHARMSYNTH_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`. They check the shapes and procedural tables, the text encoding of spectra and tables, the filter responses (slopes, passband, resonance position, comb), pitch at 44.1–96 kHz, saw harmonic levels in the output, stereo width, anti-aliasing (no folded partials from C8 at 44.1 kHz), morph, odd/even, tilt, partial count, stretch, damping, the spectral filter in the synth, level matching between spectra, the voice cap and release, click-free retriggering, legato glide and note fallback, pitch bend, the sustain pedal, resynthesis analysis (pitch, trimmed start, harmonic levels within 1 dB, decay, a weak fundamental, silence), an analyse → play → re-analyse round trip, scan timing and looping, every preset at 44.1 and 192 kHz, and random and extreme settings.

`-DHARMSYNTH_BUILD_SCREENSHOT=ON` builds `HarmonicSynthScreenshot`, which renders the editor to PNG (run it under `xvfb-run` on Linux).

The Windows installer script is `installer/HarmonicSynth.iss`. CI (`.github/workflows/harmonic-synth.yml`) builds Windows and Linux with pluginval at strictness 5 and the Windows installer; the shared `macos.yml` builds the universal macOS VST3 + AU with auval and a `.pkg`.

## Audio-thread rules

Parameter pointers are cached in the constructor, voices and the table are fixed-size, and `processBlock` allocates nothing. MIDI is handled sample-accurately by splitting the block at each event. The spectra and the table are stored as atomics, so drawing in the editor and importing a sound are lock-free; analysis runs on the message thread.
