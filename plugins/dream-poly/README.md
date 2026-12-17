# Dream Poly

A Juno-style analog polyphonic synthesizer (VST3 + Standalone, JUCE 8). It is plan product 15, which merges the "Dream Poly" style plug-in with the TAL-U-NO-LX feature set (arp, chorus I/II/I+II, MIDI learn) and the voice and filter ideas from Diva. Version 1.1.0 (wave 2, product 60) adds four classic voice models: **Jupiter**, **Prophet**, **OB** and **CS** style.

## Features

- **Voices:** 8-voice polyphony with Poly, Unison (stacked, detuned, stereo-spread) and Mono (legato or retrigger) modes, portamento, and per-voice analog drift.
- **Oscillator models:** DCO (Juno-style, plus an optional second detuned saw), VCO (analog slope curvature, triangle blend, extra drift), Sync (hard-sync slave with ratio control) and Digital FM (sine carrier and modulator). All share band-limited saw/pulse, a sub oscillator one octave down, white noise, pulse width with LFO PWM, 16'/8'/4' range and fine tune.
- **Filter models:** 24 dB ladder, 18 dB diode ladder, 12 dB OTA, a state-variable filter with an LP-BP-HP morph, and an MS-20 style filter with clipped resonance. All are zero-delay-feedback designs with drive, key follow, velocity and bipolar envelope amount.
- **Oversampling:** 1x, 2x or 4x for the oscillators and filter, with a half-band decimator. The plug-in always reports a fixed 12-sample latency so switching never shifts timing.
- **MPE:** per-note pitch bend (1 to 96 semitones, default 48), channel pressure and slide (CC74) to filter cutoff, in Poly mode.
- **HPF:** Juno-style 4-position high-pass (Boost, Flat, 250 Hz, 700 Hz).
- **Envelopes:** separate filter and amp ADSRs with live curve displays, plus a Gate VCA mode.
- **LFO:** triangle, sine, square, sample and hold and ramp, with delay fade-in and depth to pitch, filter and amp. The mod wheel adds vibrato and filter movement.
- **Chorus:** BBD-style stereo chorus with the Juno modes Off / I / II / I+II and a mix control.
- **Arpeggiator:** Up, Down, Up/Down, Random, As Played and Chord patterns, 1 to 4 octaves, 1/4 to 1/32 and triplet rates, gate, swing and Hold. It syncs to the host tempo and transport.
- **MIDI:** velocity, pitch bend (1 to 12 semitones), mod wheel (CC1), sustain pedal (CC64), all-notes-off, and **MIDI learn** (click a knob, move a hardware control; mappings are saved with the project).
- **Voice models (1.1):** Dream (the original voice) or a Jupiter-, Prophet-, OB- or CS-style two-oscillator voice, each with its own modulation path and filter. See below.
- **Presets:** 82 factory sounds in 13 categories (Pad, Keys, Brass, Bass, Lead, Pluck, Arp, FX, Init, Jupiter, Prophet, OB, CS), and user presets saved to `Documents/Dream Poly/Presets`. The sounds are also exposed as host programs.
- **UI:** a full panel with a filter-response display, envelope curves, an oscilloscope, a level meter, a voice indicator and an on-screen keyboard.

## Voice models (1.1.0)

The **Voice Model** menu in the new VOICE MODEL panel picks the voice architecture. **Dream** is the 1.0 voice, unchanged (the Osc Model and Filter Model menus pick its oscillator and filter). The four classic models replace both with a fixed two-oscillator voice: oscillator 1 uses the existing Saw, Pulse, PW, PWM, Sub and Noise controls, and oscillator 2 has its own wave (saw, pulse, triangle, sine, noise), level, semitone interval and fine tune. The filter, envelopes, LFO, chorus, HPF, arp, MPE, voices and oversampling all work in every model. Three knobs change meaning with the model, and their labels change with it:

| Model | X-MOD knob | ENV knob | CHARACTER knob | Filter |
| --- | --- | --- | --- | --- |
| Jupiter | **X-MOD**: VCO 2 frequency-modulates VCO 1 | **ENV>VCO1**: filter envelope to VCO 1 pitch, up to 24 semitones either way | **SLOPE**: 12 dB to 24 dB | IR3109-style 4-pole OTA cascade, feedback and output blended between the 2-pole and 4-pole taps |
| Prophet | **PM OSC B**: Poly-Mod from Osc B (up to 4 octaves on Freq A) | **PM ENV**: Poly-Mod from the filter envelope | **PM DEST**: Freq A, PW A or Filter, blending in between | CEM3320-style 24 dB ladder with an asymmetric input and no bass compensation at high resonance |
| OB | **X-MOD**: VCO 2 frequency-modulates VCO 1 | **ENV>VCO1** | **MODE**: low-pass, notch, band-pass, high-pass | 12 dB SEM-style state-variable filter that never quite self-oscillates |
| CS | **RING**: ring modulator (oscillator 1 x oscillator 2) | **ENV>OSC1** | **HPF**: series resonant high-pass, 20 Hz to 2.5 kHz, follows Key | resonant 12 dB high-pass into a resonant 12 dB low-pass |

- **Sync** hard-syncs oscillator 1 to oscillator 2. Sweep oscillator 1 with the ENV knob (PM ENV to Freq A in the Prophet) for the classic sync lead.
- **Touch** sets how far aftertouch opens the filter. Dream Poly now reads channel pressure (outside MPE) and polyphonic aftertouch. In the CS model, velocity adds brilliance too, and aftertouch adds vibrato and a little level, as on the CS-80.
- **Vintage** gives each voice slot its own small offsets in cutoff (up to a third of an octave), envelope speed, tuning and level, like the voice cards of a vintage poly. The VCO models also drift more than the Juno DCO (most of all the OB).

The 1.1 parameters are appended after the existing ones, so sessions, presets, automation and host program numbers from 1.0 load unchanged (Voice Model defaults to Dream), and the Dream voice renders sample-for-sample the same as 1.0. The 20 new presets (five per model) are appended after the 1.0 presets.

Screenshots: [Jupiter](docs/jupiter.png), [Prophet](docs/prophet.png), [OB](docs/ob.png), [CS](docs/cs.png).

## Using it in Ableton Live

Insert Dream Poly on a MIDI track as an instrument. For an arpeggio, switch Arp on and play or hold notes. To play a chord with the arp from a clip, draw the notes as a chord.

## Layout

```
Source/Engine/DreamEngine.*   JUCE-free synth engine (voices, filter, LFO, chorus, arp)
Source/Params.*               parameter layout and the engine settings bridge
Source/Presets.*              82 factory presets
Source/PluginProcessor.*      audio + MIDI processing, MIDI learn, state, user presets
Source/UI/                    editor and look-and-feel
Tests/engine_test.cpp         engine tests (pitch, filter, envelopes, voices, arp, chorus, voice models, stability)
Tests/Screenshot.cpp          renders the editor for each voice model (-DDP_BUILD_SCREENSHOT=ON, run under xvfb-run)
installer/DreamPoly.iss       Inno Setup installer
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DreamPoly_VST3
```

The VST3 is `build/DreamPoly_artefacts/Release/VST3/Dream Poly.vst3`. Run the engine tests without JUCE with `cmake -S . -B build-tests -DDP_BUILD_TESTS=ON -DDP_TESTS_ONLY=ON` then `cmake --build build-tests` and `ctest --test-dir build-tests`. Compile `installer/DreamPoly.iss` with Inno Setup after a Windows build. CI (`.github/workflows/dream-poly.yml`) runs the engine tests, builds on Windows and Linux, validates with pluginval at strictness 5, and builds the Windows installer.

The voice model tests check that the Dream voice ignores every 1.1 control, the pitch of both oscillators in every model and oversampling setting, that each filter closes, hard sync (the period follows oscillator 2), cross-mod, every Poly-Mod destination, the OB modes, the CS high-pass and ring modulator, channel and polyphonic aftertouch, CS velocity brilliance, the Vintage voice spread, and random-setting fuzzing.

## Not included

The models are Diva-inspired approximations rather than circuit-level component simulations. The classic voice models capture each instrument's architecture and character; they are not copies of any instrument's circuits, panels or presets.
