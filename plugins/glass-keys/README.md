# Glass Keys

An FM synth for bells, plucks, electric pianos and glassy pads (Windows VST3, also builds as Standalone; macOS comes from the shared macOS workflow). Original code and design. Version 1.1 (wave 2) grows the engine from four to **six operators** with the **32 DX-style algorithms** and adds **DX7 patch import**. The classic four-operator mode (Operator-style, 11 algorithms) is still there and old presets and projects load unchanged.

![Glass Keys with a DX-style electric piano](docs/dx-tine-piano.png)

## Sound engine
- 6 operators (A-F). **43 algorithms**: the 11 classic ones (use A-D only, E and F are ignored so old patches sound exactly as before) followed by **DX 1 to DX 32**, which use all six operators. The algorithm is drawn live in the UI (click the diagram to cycle, or use the menu). A is the main carrier; higher operators modulate lower ones.
- Feedback sits on the operator the chosen algorithm names (D for the classic ones, the DX chart's feedback operator for DX 1-32).
- A **Transpose** parameter (-24..+24 st) shifts the pitch of every note; DX imports use it for the voice's transpose setting.
- Per operator: Level, Ratio (coarse table 0.25-32) + Fine, Fixed-frequency mode, 8 waveforms (Sine, Half, Abs, Pulse, Even, Triangle, Band-limited Saw, Band-limited Square), Velocity, Key Scale, LFO AM, ADSR with a live curve.
- Global pitch envelope (Pitch Env amount in semitones, positive or negative, and its time), used for kick-like zaps and plucky chirps.
- A Click (noise transient) for plucks, 16 voices, mono/legato mode with glide, pitch bend (range up to 24 st), mod wheel, sustain pedal.
- Multimode filter (LP12, LP24, HP12, BP12) with its own ADSR, key tracking, velocity and LFO modulation.
- LFO per voice (sine, triangle, ramp, square, sample and hold) with fade-in to pitch, FM amount, filter and amplitude.
- Effects: stereo chorus, ping-pong delay, reverb. Key Spread pans notes across the stereo field.
- **Macros** (first three parameters, so they land on Live's first Configure / Push knobs): **Brightness** scales how hard the modulators drive the carriers (and opens the filter), **Glass** detunes modulators into inharmonic bell ratios, **Decay** stretches every envelope from 0.25x to 4x.
- 49 factory presets: the original 36 (Bells, Plucks, Keys, Pads, Bass & Lead, Textures) plus 13 six-operator **DX 6-Op** patches (tine piano, tubular bells, marimba, slap bass, brass stab, clav, harp, glass organ, vibes, slow strings, kalimba, crystal choir, bass). They are original patches in the DX style, not copies of any factory DX7 sound. Save and Load buttons write `.gkpreset` files to `Documents/Glass Keys/Presets`; they show up in the preset menu.

## DX patch import
Press **DX7 .syx** in the preset bar and choose a file. Read: a single-voice SysEx dump (155 data bytes), a 32-voice bank dump (4096 data bytes), a file with several dumps in it, or the same data without the SysEx framing (128, 155 or 4096 raw bytes). A bank appears under **Imported DX7** in the preset menu and voice 1 loads straight away; a bad checksum is reported but the voices are still loaded. Other files (non-Yamaha SysEx, text, truncated dumps) are rejected with a message.

What carries over: algorithm (DX 1-32), feedback level, operator ratios (coarse, fine and detune, up to ratio 32) and fixed-frequency operators, operator output levels, velocity sensitivity, LFO speed, delay, waveform and pitch depth, LFO amplitude modulation depth, transpose, and the patch name. The 4-rate / 4-level envelopes are reduced to attack, decay, sustain and release (the first rate sets the attack, the second or third rate the decay, the third level the sustain, the fourth rate the release), and the pitch envelope keeps only its first move.

What does not: keyboard level and rate scaling, breakpoint curves, envelope levels that rise again after the peak, oscillator key sync, and the exact DX7 level curves. It is a close sound-alike starting point rather than a bit-exact DX7, so expect to tweak by ear. Algorithms 4 and 6 use a feedback loop across several operators on the original; here they use plain feedback on operator 6 instead. The algorithm tables were written from the published DX7 algorithm chart and are checked by tests for structure (carriers, modulation order, feedback operator) but not against hardware.

Parameter IDs are frozen: never rename them after release. New in 1.1 are `op5_*`, `op6_*` and `transpose`; the `algo` choice only had entries appended and the ratio table only had entries appended, so saved states from 1.0 load unchanged.

## Use in Ableton Live
Glass Keys is an instrument: put it on a MIDI track and play it from a clip or controller. Live Standard cannot load third-party plug-ins as MIDI effects, so it does not try to.

## Build (Windows, Visual Studio 2022 + CMake)
```
cmake -S plugins/glass-keys -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GlassKeys_VST3
```
Copy `Glass Keys.vst3` to `C:\Program Files\Common Files\VST3`, then in Live enable Preferences > Plug-ins > Use VST3 Plug-in System Folders and Rescan. Add `-DJUCE_DIR=<path>` to use a local JUCE checkout (default fetches 8.0.15). JUCE is AGPLv3 or commercial; check the licence tier before selling. `installer/GlassKeys.iss` builds an Inno Setup installer.

## Tests
`-DGK_BUILD_TESTS=ON -DGK_TESTS_ONLY=ON` builds `gk_engine_test` (no JUCE): every preset at three pitches is finite, audible, bounded and eventually silent; Brightness brightens and Decay lengthens; velocity, all 11 classic algorithms x 8 waveforms, all 43 algorithms with six full-level operators, algorithm table structure (modulation order, carriers, feedback operator), proof that operators E and F leave classic algorithms bit-identical, DX7 import (single voice, 32-voice bank, packed and unpacked forms, checksums, several dumps in one file, truncated and wrong-maker files, 300 fuzzed dumps), the DX to Glass Keys mapping (ratios, fixed frequency, levels, times, transpose), polyphony cap and stealing, mono legato, sustain pedal, 400-iteration random-parameter stress, two CPU checks (16 voices of a dense four-operator patch is about 15% of one core here, 16 six-operator voices about 7%) and parameter-table integrity. CI also runs the engine tests under AddressSanitizer and UBSan, runs pluginval at strictness 5 and builds the installer. `-DGK_BUILD_SCREENSHOT=ON` builds `GlassKeysScreenshot`, which renders the editor to PNG (run it under `xvfb-run` on Linux); the images in `docs/` come from it.

## Known limits
- Not yet listened to or loaded in Live; no audio hardware was available while building. Preset tuning by ear is the next step.
- Saw and square use band-limited tables chosen from each operator's base pitch, so they stay clean as carriers; heavy FM on top still creates some aliasing like any non-oversampled FM synth.
- The six-operator algorithms have not been compared to a real DX7 or Dexed by ear. A CPU check of 16 voices of a six-operator DX patch measured about 7% of one core in CI-style conditions here.
- Operator ratios use a stepped table plus Fine; there is no per-operator envelope looping or per-operator pitch envelope yet (the pitch envelope is global).
- No Windows hardware check of the UI scale; the editor is resizable (780 px to 2080 px wide) with a fixed aspect ratio.
