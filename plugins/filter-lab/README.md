# Filter Lab

A multimode filter with three modulators and radio / phone voicings, as a VST3 / AU effect.

- **Filter:** low-pass, high-pass, band-pass, notch and a resonant peak (bell), 12 or 24 dB/oct, with drive ahead of the filter. A live response display shows the modulated curve.
- **Envelope follower:** the input level moves the cutoff (up to 6 octaves, positive or negative) with attack, release and sensitivity.
- **LFO:** sine, triangle, saw, square and sample-and-hold; free-running or locked to host tempo (1 bar to 1/32, with triplets); stereo offset.
- **Step sequencer:** 2 to 16 draggable steps, 1 bar to 1/32 rate, glide, locked to the host transport (free-runs when stopped). Random and Clear buttons.
- **Voices:** AM radio, telephone, walkie-talkie, megaphone and tiny speaker (band-limiting, presence peak, grit, hiss), blended with the Voice knob.
- **Presets:** 35 factory presets (static, envelope, LFO, sequencer, voices) plus user presets saved to `Documents/Filter Lab/Presets`.

The first eight parameters (Mode, Cutoff, Resonance, Drive, Envelope Amount, LFO Amount, Sequencer Amount, Mix) are the ones Ableton Live shows first in Configure mode and on Push.

## Build

```
cmake -S plugins/filter-lab -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target FilterLab_VST3
```

The DSP lives in `Source/FilterEngine.h` with no JUCE dependency; `Tests/engine_test.cpp` checks the filter responses, modulators, voices and stability:

```
cmake -S plugins/filter-lab -B build-tests -DFILTERLAB_BUILD_TESTS=ON -DFILTERLAB_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

CI (`.github/workflows/filter-lab.yml`) builds Windows and Linux VST3 with pluginval, a Windows installer (`installer/FilterLab.iss`), and an unsigned universal macOS VST3 + AU with auval and a `.pkg`.
