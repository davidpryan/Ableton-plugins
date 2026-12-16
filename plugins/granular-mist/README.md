# Granular Mist

A granular and spectral effect for Ableton Live (Windows VST3, also builds as a Standalone app). Original code and design by OlAudio. One plug-in, three engines, one shared wet chain, an XY morph pad and a sample mode.

| Mode | What it is |
|---|---|
| **Cloud** | Granular clouds cut from the live input (last 4 seconds) or from a loaded audio file, with per-grain filter, drive, detune, pitch scatter and quantizer |
| **Echo** | Granular reverse / pitch-shifting echo with recycle feedback, ping-pong, drift and a second harmony voice |
| **Spectral** | Spectrum freeze, blur, frequency shift, tilt, gate and a tuned chord resonator (adds a 2048-sample latency, reported to the host) |

After the engine every mode shares the same output chain: low cut, high cut, stereo width, reverb tail, ducking, dry/wet mix and output gain.

Highlights: 42 factory presets plus Init in six categories (9 with XY morph), user presets, A/B compare, undo/redo, hover help on every control, resizable UI (75% to 200%), Live-friendly parameter order. Parameter IDs are frozen: never rename them after release.

## Using it in Live

Put Granular Mist on an audio track (or a return with Mix at 100%). Pick a mode in the top bar, pick a preset, then play with the **Freeze** button and the **XY pad**. Mono tracks are fine (mono in, stereo out). Parameters are ordered so the first Configure / Push bank is Mode, Mix, Freeze, Macro X, Macro Y, Grain Size, Density, Pitch.

## Controls

Every control has a tooltip and its description appears in the help line at the bottom. Double-click a knob to reset it, Ctrl/Cmd-drag for fine adjustment, click a value to type one (for example `-12`, `250 ms`, `2.5k`, or a note name such as `F#1`).

### Top bar
- **Mode**: Cloud / Echo / Spectral.
- **Preset browser**: `<` `>` step through presets, the name opens a menu grouped by category (Clouds, Textures, Echo/Crystal, Freeze/Pads, Rhythmic, Sample, User). **Save** stores a user preset (`*.gmpreset` XML in `Documents\OlAudio\Granular Mist\Presets`). The menu also deletes user presets and opens the folder. A `*` after the name means the sound was edited.
- **A / A>B**: two complete setting slots (knobs, morph corners and sample). `A` toggles between them, `A>B` copies the current one into the other slot.
- **Undo / Redo**: every parameter change, including preset loads.
- **?**: turns the help line and tooltips on or off.

### Display
Cloud: the source waveform (live input: the right edge is "now"), the Position / Spray region shaded in orange, and every playing grain as a glowing dot (horizontal = where in the source, vertical = pan, size = level, pink = reversed). In sample mode the white line is the scan playhead. Echo: the waveform with a marker for each splice and a bright line at the echo time. Spectral: the wet spectrum as a filled curve, with the resonator notes and their harmonics as orange lines. The grain count and IN / OUT meters are always shown. Drop an audio file on the display to load it as a sample.

### Cloud page
| Control | What it does |
|---|---|
| Size | Grain length, 5 to 500 ms |
| Density | Grains per second, 0.5 to 200 (or locked to tempo with Sync + Rate) |
| Position | Where grains are taken from: live = how far back in the last 4 s; sample = position in the file |
| Spray | Random scatter around Position (up to 2 s) |
| Pitch | Pitch of every grain, -24 to +24 semitones |
| Scatter | Random pitch per grain, 0 to 24 semitones |
| Quantize | Snap grain pitches to Semitone, Octave, Oct+5th, Major, Minor or Pentatonic |
| Reverse | Chance a grain plays backwards |
| Window | Grain envelope: Hann, Gauss, Triangle, Trapezoid, Perc, Reverse Perc |
| Spread | Random pan per grain |
| Jitter | Randomness of grain timing (0 = regular, 100% = random) |
| Feedback | Feeds the wet signal back into the capture buffer |
| Scan | Sample mode: playhead speed -2x to +2x (0 holds one spot) |
| Source / Load Sample | Live input or a loaded file (WAV, AIFF, FLAC, MP3, up to 60 s) |
| Sync / Rate | Lock the grain rate to the host tempo (1/64 to 1 bar, triplets and dotted values) |

**Grain FX**: *Filter* (Off, Low-pass, Band-pass, High-pass), *Cutoff*, *Random* (up to 3 octaves per grain), *Resonance*, *Drive* (per-grain saturation) and *Detune* (up to 100 cents per grain).

### Echo page
Time (10 ms to 2 s, or Sync + Rate), Splice (slice length), Pitch (shift per pass), Reverse switch, Recycle (feedback), Tone (dark to bright feedback filter), Spread (ping-pong), Jitter, Drift (random pitch up to 50 cents) and a **Harmony** group with a second splicer voice (Pitch, Mix).

### Spectral page
Blur (smear up to 4 s), Fade (freeze crossfade time), Drift (movement in the frozen spectrum), Gate (removes quiet bins), Shift (-24 to +24 semitones), Tilt, and the **Resonator**: Resonance, Root note, Sharpness and Chord (Single, Octave, Fifth, Major, Minor, Sus4, Maj7, Min7). Note names use C3 = MIDI 60 (middle C), so the default root C2 is MIDI 48.

### Output strip (all modes)
Input, Low Cut, High Cut, Width, Reverb, Size, Decay, Duck (lowers the wet signal while the input is loud), Mix, Output and a big **FREEZE** button. Freeze holds the clouds (Cloud), the loop (Echo) or the spectrum (Spectral).

## XY morph

The pad on the right blends four stored snapshots. Corners are A (top-left), B (top-right), C (bottom-left) and D (bottom-right).

1. Dial in a sound with the knobs and press **Store A**.
2. Change the sound, press **Store B**, and repeat for **C** and **D**.
3. Switch **Morph On**. Drag the dot, or automate / map **Macro X** and **Macro Y**: every morphable knob now follows the bilinear blend of the four corners. Knobs keep their own position and show a thin orange arc and dot at the morphed value so you can see the motion.

Morphed parameters are all continuous knobs except Mix, Input and Output (and the macros themselves). Mode, source, windows, quantizer, filter type, chord, root and every switch always follow their own controls. Store captures the *knob* values. Corners are saved with the project, with A/B slots and with presets; in a fresh preset all four corners equal the knobs. Factory presets with morph (Weather Front, Texture Atlas, Glass Tide Pools, Prism Delay, Time Folds, Ghost Chord Choir, Slow Dissolve, Pulse Engine, Sample Playground) ship four different corners.

## Sample mode

Set **Source** to *Sample* (or press **Load Sample**, or drop a file onto the display). Files are decoded on a background thread, mono files are duplicated to stereo and anything longer than 60 s is truncated. The file path is saved with the project and presets and reloaded automatically if the file still exists. Use **Position** to choose where to play, **Scan** to move through the file, and **Spray**, **Size** and **Density** to shape the cloud. MP3 decoding uses Windows' built-in decoder.

## Install (Windows)

Run `GranularMist-1.0.0-Setup.exe`; it installs `Granular Mist.vst3` to `C:\Program Files\Common Files\VST3` (administrator rights needed). Manual install: copy the whole `Granular Mist.vst3` folder there yourself.

In Live: *Preferences > Plug-ins*, switch on **Use VST3 Plug-in System Folders**, press **Rescan**, then find *Granular Mist* under Plug-ins > VST3 > OlAudio.

## Build

Windows (Visual Studio 2022 + CMake): `scripts\build-windows.bat` (or `scripts\build-windows.ps1 -Pluginval -Install`). It builds into `build-gm` at the repository root, runs the DSP tests and prints the bundle path. Then compile the installer with Inno Setup 6: `iscc installer\GranularMist.iss`.

Any platform, by hand:

```
cmake -S plugins/granular-mist -B build-gm -DCMAKE_BUILD_TYPE=Release -DMIST_BUILD_TESTS=ON
cmake --build build-gm --config Release --target GranularMist_VST3 mist_engine_test
```

JUCE 8.0.15 is fetched automatically; add `-DJUCE_DIR=<path>` to use a local checkout. JUCE is AGPLv3 or commercial; check the licence tier before selling. CI (`.github/workflows/granular-mist.yml`) builds on Windows and Linux, runs the DSP tests and pluginval at strictness 5, and uploads the VST3 and the Windows installer.

## Feature comparison

Described generically; Granular Mist is an independent plug-in and is not affiliated with or endorsed by any other product.

| Reference feature set | Granular Mist |
|---|---|
| Granular clouds with XY macro morph and per-grain FX | Cloud mode, 4-corner XY morph pad with Macro X/Y, per-grain filter / drive / detune / random cutoff / pitch scatter and quantizer |
| Sample-based granulator (Granulator III style) | Sample source with file load and drag and drop, scan speed, position, spray, density, window shapes, reverse probability, grain visualization with scan playhead |
| Granular reverse / pitch echo (Crystallizer style) | Echo mode: splice length, reverse, pitch per pass, recycle, tone, ping-pong, jitter, drift, harmony voice, tempo sync |
| Spectral time / blur / resonator style freeze effects | Spectral mode: spectral freeze with fade, blur, frequency shift, tilt, gate, drift and a tuned chord resonator |
| Shared wet processing | Low / high cut, width, reverb with size and decay, ducking, mix, output, input gain, freeze button on every mode |
| Workflow | 42 presets, user preset files, A/B, undo/redo, resizable UI, tooltips and help line, Live Configure bank mapping |

## Known limits
- The Spectral mode reports 2048 samples of latency; Live compensates automatically.
- Tuning by ear and CPU profiling in Live are the next step.
