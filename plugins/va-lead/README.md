# VA Lead

A virtual-analog lead and pad synthesizer (VST3 + Standalone, JUCE 8). It is plan product 19, which merges the feature sets of **Sylenth1** (two parts of two oscillators, two filters, arp, full effects section, 8 to 12 slot mod matrix) and **Spire** (cross-modulation oscillator modes, vowel filter, step-sequenced arp, ensemble, four envelopes) into one light synth for leads, plucks, supersaws and pads.

## Features

- **Oscillators:** four oscillators in two parts (A1 A2, B1 B2). Sine, triangle, band-limited (PolyBLEP) saw and pulse with pulse width, and noise. Each has octave, semi, fine, start phase, level and pan, plus a phase mode (Free, Retrig, Random).
- **Unison:** up to 8 detuned voices per oscillator with stereo spread, so a single part can be a hypersaw.
- **Cross modulation (Spire style):** in each part the second oscillator modulates the first with FM, ring mod, hard sync (sweeping the carrier up to three octaves) or AM.
- **Filters:** two filters per voice with LP12, LP24, BP12, BP24, HP12, HP24, notch, a nonlinear 4-pole ladder, a comb and a vowel (A E I O U formant) filter. Cutoff, resonance, drive, key tracking, envelope amount and velocity. Routing: Split (A to F1, B to F2), Serial, Dual or F1 only. A live response curve shows both filters.
- **Envelopes:** an amp envelope (with velocity sensitivity) and three mod envelopes, all ADSR with analog-style exponential curves and live curve displays.
- **LFOs:** three per voice with sine, triangle, saw up/down, square, sample and hold and smooth random shapes. Free rate or tempo sync (1/1 to 1/32 including triplets and dotted), start phase, fade-in and key retrigger.
- **Mod matrix:** 12 slots, each with a source, destination, bipolar amount and an optional "via" source that scales the amount. 13 sources (LFOs, mod envelopes, velocity, key, mod wheel, aftertouch, pitch bend, per-note random, constant) and 21 destinations (pitch, per-part pitch, cutoffs, resonances, pulse width, part levels, amp, pan, unison detune, cross-mod amounts, filter drive, LFO rates).
- **Voices:** up to 16 voices in Poly, Mono and Legato modes, glide (always or legato only), pitch bend range, master tune and analog drift. Sustain pedal, mod wheel, aftertouch and all-notes-off are handled.
- **Arpeggiator and step sequencer:** Up, Down, Up/Down, Down/Up, Random, As Played, Chord and Converge, 1 to 4 octaves, ten rates (including triplets and dotted), gate, swing, hold and humanize. A 16-step pattern with per-step on/off, transpose, velocity and gate (above 100% ties into the next step) and a variable pattern length. It follows host tempo and transport.
- **Effects:** distortion (soft, hard, fold, crush, tube), phaser (4/6/8 stages), chorus I, chorus II, ensemble and flanger, three-band EQ, ping-pong stereo delay with sync and a tone control, a feedback-delay-network reverb with pre-delay and width, a compressor and an output limiter.
- **Presets:** 62 factory sounds in 7 categories (Lead, Pluck, Pad, Bass, Keys, Arp, FX), including patches aimed at the Purity Ring, Oxis, Grimes, Burial and Samia sounds. User presets save to `Documents/VA Lead/Presets`. The factory sounds are also exposed as host programs.
- **UI:** four pages (Sound, Mod, Arp, FX), a scope, a level meter, a voice counter, an on-screen keyboard and a resizable window. Double-click any knob to reset it; hover to read its value.
- All parameters (about 280) are exposed to the host for automation.

## Using it in Ableton Live

Put VA Lead on a MIDI track as an instrument. Live Standard cannot host third-party MIDI effects, so the arpeggiator is built in: switch Arp on, hold a chord and play.

## Layout

```
Source/Engine/Params.*        parameter table (ids, ranges, choices) shared by engine, host wrapper and presets
Source/Engine/Dsp.h           oscillator helpers, SVF, ladder, comb, vowel filter, envelope, biquad
Source/Engine/VaEngine.*      JUCE-free voice engine, mod matrix, arpeggiator
Source/Engine/Fx.*            effects chain
Source/Presets.*              factory presets (text specs applied on top of the init patch)
Source/PluginProcessor.*      host wrapper, MIDI, state, user presets
Source/UI/                    look and feel, controls, displays, editor
Tests/engine_test.cpp         engine tests (pitch, filters, cross mod, matrix, arp, FX, presets, fuzz, sample rates)
Tests/Screenshot.cpp          renders each editor page to PNG
installer/VALead.iss          Inno Setup installer
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target VALead_VST3
cmake --build build --config Release --target valead_engine_test && ./build/valead_engine_test
```

CI builds on Windows and Linux, runs the engine tests and validates the VST3 with pluginval at strictness 8.
