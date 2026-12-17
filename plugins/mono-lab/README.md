# Mono Lab

A ladder and acid mono synth (wave 2, product 59): polyBLEP saw/pulse oscillator with sub and noise, three analog filter models, a 16-step acid sequencer with accent and slide, glide, LFO, distortion and a tempo-synced ping-pong delay. JUCE 8, VST3 and AU (macOS), Windows installer.

**Signal flow:** oscillator → filter drive → ladder filter → amp → distortion (all at 2x, then a zero-latency IIR half-band) → DC blocker → ping-pong delay → volume.

| Section | What it does |
|---|---|
| Oscillator | Wave blends saw into pulse; PW (LFO-modulatable), Sub (square one octave down), Noise, Tune and Fine. |
| Filter | **Ladder 24** (Moog-style transistor ladder), **Ladder 12** (its 2-pole tap) and **Diode Acid** (303-style diode ladder: coupled stages, softer slope, rounder resonance). Cutoff, Resonance (self-oscillates above ~95%, in tune with Key Track at 100%), Env Mod (up to 4.5 octaves), Decay, Accent, Drive, Key Track. |
| Envelopes | Filter attack / sustain / release (Decay is in the filter section) and amp ADSR. Accented notes use a short filter decay and feed an accent "capacitor", so accents in a row build up like the 303. |
| Voice | Glide (time), Glide Mode (Legato: only overlapping notes slide; Always), Trigger (Retrigger or Legato), and post-amp distortion (Overdrive, Distortion, Fuzz), level-matched. |
| LFO | Sine, triangle, saw, square, S&H; free rate or synced to the host bar (1/1 to 1/16, triplets and dotted). To cutoff (±3 oct), pitch, PW. Mod wheel adds vibrato. |
| Delay | Ping-pong, 1/16 to 1/2 at the host tempo, feedback with a tone low-pass and a 120 Hz high-pass in the loop. |
| Sequencer | 16 steps, each with note (−12 to +24 semitones), gate, accent and slide. **Play on Key**: hold a key and the pattern runs from that note (aligned to the host grid when the transport is playing). **Play with Host**: runs while the transport plays, from Root; a held key transposes it. Rate 1/8, 1/16, 1/16T, 1/32; Length 1–16; Swing (50–75%); Gate length. Slides hold the gate into the next step and glide (60 ms, or the Glide time). |

In the pattern editor, drag a step's note up or down (or use the mouse wheel), click GATE / ACC / SLIDE to toggle (drag across to paint), and use **Random** (new acid line in minor pentatonic with random accents and slides), **Clear**, rotate (<< >>) and octave buttons. The pattern is saved with the session and in presets. The display shows the filter's response at the live, modulated cutoff, and the output level.

With the sequencer off, MIDI plays the synth with last-note priority; velocity above 100 is an accent. 22 factory presets (Utility, Acid, Bass, Lead, Motion) plus user presets in `Documents/Mono Lab/Presets`. The first eight parameters (cutoff, resonance, env mod, decay, accent, glide, distortion, volume) are the ones Live shows in Configure mode and on Push.

## The filter

Each model is a 4-state analog system (state matrix A, with the last state fed back to the input with gain k). It is discretised with the trapezoidal rule and solved implicitly every sample with the feedback inside the solve, so it stays stable and in tune right up to self-oscillation, with no unit delay in the loop. The cutoff is prewarped so the resonant peak lands exactly on the set frequency for every model (the frequency where the open loop's phase reaches −180° and the self-oscillation gain are found numerically at start-up). A soft limiter on each stage bounds self-oscillation and gives the ladder its round overdrive. `filterResponseDb` gives the exact analog response, used by the editor and the tests.

## Build

```
cmake -S plugins/mono-lab -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MonoLab_VST3
```

Engine tests need no JUCE: `cmake -S plugins/mono-lab -B build-tests -DMONOLAB_BUILD_TESTS=ON -DMONOLAB_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`. They check the filter models (slopes, peak position, self-oscillation gain), that the digital ladder matches the analog response at several cutoffs and resonances, self-oscillation pitch and level, oscillator pitch at 44.1–96 kHz, glide in both modes, legato, sequencer timing against the host, swing, slides as one gate, rests, transport stop, accent level, delay timing, levels with drive, pattern parsing, extreme settings at 44.1–192 kHz, and that every preset is in range and renders finite audio.

`-DMONOLAB_BUILD_SCREENSHOT=ON` builds `MonoLabScreenshot`, which renders the editor to PNG (run it under `xvfb-run` on Linux).

The Windows installer script is `installer/MonoLab.iss`. CI (`.github/workflows/mono-lab.yml`) builds Windows and Linux with pluginval at strictness 5 and the Windows installer; the shared `macos.yml` builds the universal macOS VST3 + AU with auval and a `.pkg`.

## Audio-thread rules

Parameter pointers are cached in the constructor, all DSP state (including the 2.6 s delay lines) is allocated in `prepareToPlay`, and `processBlock` allocates nothing. MIDI is handled sample-accurately by splitting the block at each event. The pattern is stored as 16 atomics, so the editor edits it lock-free.
