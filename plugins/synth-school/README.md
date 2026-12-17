# Synth School

A guided synth that teaches synthesis while you play it (wave 2, product 74). JUCE 8, VST3 and AU (macOS), Windows installer.

The synth is a plain subtractive design so every stage can be heard and seen on its own. Around it sit three teaching tools in the right-hand panel.

**Signal flow:** 2 oscillators (sine / triangle / saw / square, PolyBLEP) + sub sine + noise → state-variable filter (low-, high- or band-pass) → amp → soft clip → volume. Two ADSR envelopes (amp and filter), one LFO (sine, triangle, saw, square, sample & hold) that can move pitch, cutoff, amp or pulse width, 8-voice poly or mono with glide.

| Tool | What it does |
|---|---|
| **Lessons** | Eight short lessons: oscillators, the filter, amp envelope, filter envelope, layers and detune, LFO, mono / glide / bass, and a final pad project. Each step says what to do and why it sounds that way. Steps tick off by themselves when the real knobs reach the right values, in order, and the knobs for the current step glow. Progress is saved with the project. |
| **Challenges** | Ten sound-matching puzzles (three difficulty levels). **Hear target** plays a hidden patch, **Play mine** plays yours on the same note, **Check my sound** scores you 0-100 (80 passes) on tone, envelope and movement, and tells you which is furthest off and which way to go. Best scores are saved. |
| **Explain** | 21 factory presets (bass, lead, pad, keys, pluck, FX), each with a plain-language explanation and a "what to look at" list. The knobs it talks about glow. |
| **Live views** | Signal-flow meters per stage (hover a stage to light up its knobs), a filter response curve, both envelopes drawn together, and an output scope. Hover any control for a one-line explanation. An on-screen keyboard makes it playable in the standalone build. |

## How the challenge score works

Both patches are rendered offline on the same note (0.9 s, 24 kHz) and compared:

- **Tone (50 %)**: spectrum shape over the held part of the note, in 20 log-spaced bands, independent of level.
- **Envelope (30 %)**: loudness over 12 time windows, with a gentle penalty for being far too quiet or loud.
- **Movement (20 %)**: how the brightness changes over time (filter sweeps, LFO).

The render is deterministic, so the same patch always scores the same.

## Build

```
cmake -S plugins/synth-school -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target SynthSchool_VST3
```

Engine, lesson, challenge and preset tests (no JUCE needed): `cmake -S plugins/synth-school -B build-tests -DSYNTHSCHOOL_BUILD_TESTS=ON -DSYNTHSCHOOL_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
The tests check pitch accuracy, filter and envelope behaviour, mono and glide, voice stealing, that every lesson step can be completed and is not already met at the lesson start, that every challenge scores 100 against itself and below 80 from the default patch, and that every preset is valid and audible.
Editor screenshots: configure with `-DSYNTHSCHOOL_BUILD_SCREENSHOT=ON`, build `SynthSchoolScreenshot`, run under `xvfb-run`.

CI (`.github/workflows/synth-school.yml`) runs the engine tests, builds the VST3 on Windows and Linux, runs pluginval at strictness 5 and builds the Windows installer. macOS builds come from the shared `macos.yml`.

Wave 2 plan: the build order called for wrapping VA Lead's voice and Seed Synth's sound matching. Plug-ins build independently here, so Synth School carries its own compact voice and matcher rather than depending on those folders.
