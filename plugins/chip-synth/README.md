# Chip Synth

An 8-bit pulse, triangle and noise synth with arps (wave 2, product 64). JUCE 8, VST3 and AU (macOS), Windows installer.

**Signal flow:** voice (oscillator + sub triangle → envelope) → voice sum → DC blocker → sample-rate reduction → bit crusher → tone low-pass → volume.

| Section | What it does |
|---|---|
| Oscillator | **Pulse** (PolyBLEP, duty 5–95 %, PWM sweep), **Triangle**, **Noise Long** (15-bit LFSR hiss) and **Noise Short** (the 93-step "metallic" LFSR). Noise is pitch-tracked, so you can play it. Sub Tri adds a triangle an octave down; Tune ±24 st, Fine ±100 ct. |
| Authentic | Snaps duty to 12.5 / 25 / 50 / 75 %, steps the triangle and the envelope to 4 bits, and drops anti-aliasing, like the real chips. |
| Envelope | Attack, Decay, Sustain, Release. Sustain at zero gives plucks, drums and effects. |
| Pitch | Pitch Slide (±24 st over 5 ms–2 s) for kicks, zaps and power-ups; delayed vibrato (depth, rate, delay) with mod wheel depth; Glide in Mono mode. Pitch bend ±2 st. |
| Voices | Mono (last-note priority, falls back to held notes, legato glide) or 2 / 4 / 8 voices with oldest-note stealing. |
| Lo-fi | Bit depth 2–16, sample-rate reduction 2–48 kHz, tone low-pass. |
| Arpeggiator | Up, Down, Up/Down, Random, Played (key order) and Chord (all notes each step); 1–4 octaves; gate 10–100 %. Rate is Free (2–80 Hz, the fast "chord arp" sound at 30 Hz and up) or synced to the host tempo (1/32 to 1/2, with triplets). Synced arps line up with the host grid when the transport is playing. |

38 factory presets (leads, bass, arps, chords, drums, SFX) plus user presets saved to `Documents/Chip Synth/Presets`.

## Build

```
cmake -S plugins/chip-synth -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ChipSynth_VST3
```

Engine tests (no JUCE needed): `cmake -S plugins/chip-synth -B build-tests -DCHIPSYNTH_BUILD_TESTS=ON -DCHIPSYNTH_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
Editor screenshots: configure with `-DCHIPSYNTH_BUILD_SCREENSHOT=ON`, build `ChipSynthScreenshot`, run under `xvfb-run`.

CI (`.github/workflows/chip-synth.yml`) runs the engine tests, builds the VST3 on Windows and Linux, runs pluginval at strictness 5 and builds the Windows installer. macOS builds come from the shared `macos.yml`.
