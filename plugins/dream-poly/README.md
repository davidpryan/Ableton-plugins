# Dream Poly

A Juno-style analog polyphonic synthesizer (VST3 + Standalone, JUCE 8). It is plan product 15, which merges the "Dream Poly" style plug-in with the TAL-U-NO-LX feature set (arp, chorus I/II/I+II, MIDI learn) and the voice and filter ideas from Diva.

## Features

- **Voices:** 8-voice polyphony with Poly, Unison (stacked, detuned, stereo-spread) and Mono (legato or retrigger) modes, portamento, and per-voice analog drift.
- **DCO:** band-limited (PolyBLEP) saw and pulse, a sub oscillator one octave down, white noise, pulse width with LFO PWM, 16'/8'/4' range, fine tune.
- **VCF:** 24 dB/oct zero-delay-feedback resonant ladder filter that self-oscillates, with drive, key follow, velocity and bipolar envelope amount.
- **HPF:** Juno-style 4-position high-pass (Boost, Flat, 250 Hz, 700 Hz).
- **Envelopes:** separate filter and amp ADSRs with live curve displays, plus a Gate VCA mode.
- **LFO:** triangle, sine, square, sample and hold and ramp, with delay fade-in and depth to pitch, filter and amp. The mod wheel adds vibrato and filter movement.
- **Chorus:** BBD-style stereo chorus with the Juno modes Off / I / II / I+II and a mix control.
- **Arpeggiator:** Up, Down, Up/Down, Random, As Played and Chord patterns, 1 to 4 octaves, 1/4 to 1/32 and triplet rates, gate, swing and Hold. It syncs to the host tempo and transport.
- **MIDI:** velocity, pitch bend (1 to 12 semitones), mod wheel (CC1), sustain pedal (CC64), all-notes-off, and **MIDI learn** (click a knob, move a hardware control; mappings are saved with the project).
- **Presets:** 51 factory sounds in 8 categories (Pad, Keys, Brass, Bass, Lead, Pluck, Arp, FX, Init), and user presets saved to `Documents/Dream Poly/Presets`. The sounds are also exposed as host programs.
- **UI:** a full panel with a filter-response display, envelope curves, an oscilloscope, a level meter, a voice indicator and an on-screen keyboard.

## Using it in Ableton Live

Insert Dream Poly on a MIDI track as an instrument. For an arpeggio, switch Arp on and play or hold notes. To play a chord with the arp from a clip, draw the notes as a chord.

## Layout

```
Source/Engine/DreamEngine.*   JUCE-free synth engine (voices, filter, LFO, chorus, arp)
Source/Params.*               parameter layout and the engine settings bridge
Source/Presets.*              51 factory presets
Source/PluginProcessor.*      audio + MIDI processing, MIDI learn, state, user presets
Source/UI/                    editor and look-and-feel
Tests/engine_test.cpp         engine tests (pitch, filter, envelopes, voices, arp, chorus, stability)
installer/DreamPoly.iss       Inno Setup installer
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DreamPoly_VST3
```

The VST3 is `build/DreamPoly_artefacts/Release/VST3/Dream Poly.vst3`. Run the engine tests without JUCE with `cmake -S . -B build-tests -DDP_BUILD_TESTS=ON -DDP_TESTS_ONLY=ON` then `cmake --build build-tests` and `ctest --test-dir build-tests`. Compile `installer/DreamPoly.iss` with Inno Setup after a Windows build. CI (`.github/workflows/dream-poly.yml`) runs the engine tests, builds on Windows and Linux, validates with pluginval at strictness 5, and builds the Windows installer.

## Not included

True Diva-style component modelling (multiple oscillator/filter models), an MPE mode and an oversampling option are left for a later version.
