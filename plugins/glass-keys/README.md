# Glass Keys

A four-operator FM synth for bells, plucks, electric pianos and glassy pads (Windows VST3, also builds as Standalone). Original code and design; the feature set follows the build plan's reference (Ableton Operator: 4 operators, 11 algorithms, per-operator envelopes, waveforms, filter, LFO, built-in effects) with three macro knobs on top to keep FM friendly.

## Sound engine
- 4 operators (A-D), 11 algorithms drawn live in the UI (click the diagram to cycle). A is the main carrier; higher operators modulate lower ones.
- Per operator: Level, Ratio (coarse table 0.25-16) + Fine, Fixed-frequency mode, 8 waveforms (Sine, Half, Abs, Pulse, Even, Triangle, Band-limited Saw, Band-limited Square), Velocity, Key Scale, LFO AM, ADSR with a live curve.
- Global pitch envelope (Pitch Env amount in semitones, positive or negative, and its time), used for kick-like zaps and plucky chirps.
- Feedback on operator D, a Click (noise transient) for plucks, 16 voices, mono/legato mode with glide, pitch bend (range up to 24 st), mod wheel, sustain pedal.
- Multimode filter (LP12, LP24, HP12, BP12) with its own ADSR, key tracking, velocity and LFO modulation.
- LFO per voice (sine, triangle, ramp, square, sample and hold) with fade-in to pitch, FM amount, filter and amplitude.
- Effects: stereo chorus, ping-pong delay, reverb. Key Spread pans notes across the stereo field.
- **Macros** (first three parameters, so they land on Live's first Configure / Push knobs): **Brightness** scales how hard the modulators drive the carriers (and opens the filter), **Glass** detunes modulators into inharmonic bell ratios, **Decay** stretches every envelope from 0.25x to 4x.
- 36 factory presets (Bells, Plucks, Keys, Pads, Bass & Lead, Textures). Save and Load buttons write `.gkpreset` files to `Documents/Glass Keys/Presets`; they show up in the preset menu.

Parameter IDs are frozen: never rename them after release.

## Use in Ableton Live
Glass Keys is an instrument: put it on a MIDI track and play it from a clip or controller. Live Standard cannot load third-party plug-ins as MIDI effects, so it does not try to.

## Build (Windows, Visual Studio 2022 + CMake)
```
cmake -S plugins/glass-keys -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GlassKeys_VST3
```
Copy `Glass Keys.vst3` to `C:\Program Files\Common Files\VST3`, then in Live enable Preferences > Plug-ins > Use VST3 Plug-in System Folders and Rescan. Add `-DJUCE_DIR=<path>` to use a local JUCE checkout (default fetches 8.0.15). JUCE is AGPLv3 or commercial; check the licence tier before selling. `installer/GlassKeys.iss` builds an Inno Setup installer.

## Tests
`-DGK_BUILD_TESTS=ON -DGK_TESTS_ONLY=ON` builds `gk_engine_test` (no JUCE): every preset at three pitches is finite, audible, bounded and eventually silent; Brightness brightens and Decay lengthens; velocity, all 11 algorithms x 8 waveforms, polyphony cap and stealing, mono legato, sustain pedal, 400-iteration random-parameter stress, a CPU check (16 voices is about 17% of one core here) and parameter-table integrity. CI also runs pluginval at strictness 5 and builds the installer.

## Known limits
- Not yet listened to or loaded in Live; no audio hardware was available while building. Preset tuning by ear is the next step.
- Saw and square use band-limited tables chosen from each operator's base pitch, so they stay clean as carriers; heavy FM on top still creates some aliasing like any non-oversampled FM synth.
- Operator ratios use a stepped table plus Fine; there is no per-operator envelope looping or per-operator pitch envelope yet (the pitch envelope is global).
- No Windows hardware check of the UI scale; the editor is resizable (780 px to 2080 px wide) with a fixed aspect ratio.
