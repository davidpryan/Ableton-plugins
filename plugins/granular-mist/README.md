# Granular Mist

A granular and spectral effect for Ableton Live (Windows VST3, also builds as a Standalone app). Original code and design by OlAudio. One plug-in, three engines, one shared wet chain, an XY morph pad and a sample mode.

**New in 1.1 (wave 2):** spectral bin effects, a tempo-synced fragment sequencer for Cloud mode, and a spectral sampler that captures the input or analyses a file and plays it back time-stretched. See [What's new in 1.1](#whats-new-in-11).

| Mode | What it is |
|---|---|
| **Cloud** | Granular clouds cut from the live input (last 4 seconds) or from a loaded audio file, with per-grain filter, drive, detune, pitch scatter and quantizer |
| **Echo** | Granular reverse / pitch-shifting echo with recycle feedback, ping-pong, drift and a second harmony voice |
| **Spectral** | Spectrum freeze, blur, frequency shift, tilt, gate, a tuned chord resonator, per-bin effects and a spectral sampler (adds a 2048-sample latency, reported to the host) |

After the engine every mode shares the same output chain: low cut, high cut, stereo width, reverb tail, ducking, dry/wet mix and output gain.

Highlights: 62 factory presets plus Init in nine categories (10 with XY morph), user presets, A/B compare, undo/redo, hover help on every control, resizable UI (75% to 200%), Live-friendly parameter order. Parameter IDs are frozen: never rename them after release.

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

## What's new in 1.1

![Spectral bin FX](docs/spectral-bin-fx.png)

### Bin FX (Spectral page)
An effect applied to every FFT bin after Freeze and before the Resonator and Tilt. Pick it in **Effect**; **Mix** sets the depth. **Character**, **Motion** and **Feedback** change meaning per effect:

| Effect | Character | Motion | Feedback |
|---|---|---|---|
| Scramble | How far bins move (shuffle windows of 2 to 128 bins) | How often bins are reshuffled (0 = never, up to 20 times a second) | - |
| Spectral Delay | Delay time, 20 ms to 1.5 s | Slope: 0 = every bin the same, 100% = low bins short and high bins long (rising chirps) | Feedback of each bin, up to 90% |
| Comb | Spacing of the teeth (2 to 64 bins) | Sweep speed of the teeth | - |
| Robot | Smooths the spectrum | - | - |
| Whisper | Smooths the spectrum | - | - |
| Crush | Size of the level steps (1 to 24 dB) | Holds levels across up to 32 neighbouring bins | - |

### Spectral Sampler (Spectral page)
![Spectral sampler](docs/spectral-sampler.png)

Stores up to 1,200 hops of spectrum (12.8 s at 48 kHz, 6.4 s at 96 kHz) as magnitude and frequency per bin, then plays it back through the rest of the Spectral chain.

- **Source** *Live*: switch **Capture** on to record the input, off to stop. *File*: the loaded sample (Cloud page, or drop it on the display) is analysed automatically, resampled to the session rate so it keeps its pitch.
- **Play** replaces the input spectrum with the sample. **Speed** (-2x to +2x) stretches time without changing pitch; 0 holds one moment, negative plays backwards. **Start** and **Length** set the loop. **Scatter** reads every bin from a random nearby moment. **Cross** imposes the live input's spectral envelope on the sample, like a vocoder.
- Shift, Blur, Freeze, Bin FX and the Resonator all still apply. The strip at the top of the display shows how much is stored, the loop and the playhead.
- A live capture is kept when you switch modes, but it is not saved with the project; a File source is analysed again when the project loads.

### Fragment sequencer (Cloud page, SEQ tab)
![Fragment sequencer](docs/fragments.png)

The **FX / SEQ** tabs on the right of the Cloud page switch between Grain FX and the fragment sequencer. With **On**, the source region (from Position, **Range** long: up to 4 s of live input or the whole file) is cut into **Slices**, and each step plays one slice with the grain settings on the left.

- **Rate** sets the step length (1/64 to 1 bar). Steps follow Live's song position while the transport runs, and free-run at the session tempo when it is stopped.
- **Steps** (2 to 16) sets the pattern length; **Order** is Forward, Backward, Ping-Pong, Random, Shuffle (a new order every cycle, each slice once) or Drunk (moves to a neighbouring slice).
- **Pitch** adds a per-step pattern (Flat, Octaves, Fifths, Arp Up, Arp Down, or a fixed random melody), scaled by **Depth** and snapped by the Quantize menu.
- **Chance** skips steps at random, **Gate** sets how much of each step spawns grains (short gates are choppy), **Swing** delays every second step by up to half a step.
- Each step starts with a grain and plays its slice forward in real time. The display marks the slices, highlights the one playing and shows the steps along the bottom.

### New presets
20 new presets: **Spectral FX** (Bin Scatter, Spectral Echoes, Moving Comb, Robot Choir, Whisper Wash, Spectral Crush, and Bin Weather with morph corners), **Fragments** (Slice Shuffle, Octave Stairs, Drunk Tape, Arp Fragments, Stutter Chance, Fifth Chopper, Sample Slicer) and **Spectral Sampler** (Time Stretch Pad, Frozen Moment, Spectral Reverse, Capture And Stretch, Cross Voice, Scatter Cloud). The File-source sampler presets and Sample Slicer need a loaded sample; Capture And Stretch needs a capture.

### Compatibility
All 24 new parameters are appended after the 1.0 parameters, so 1.0 sessions, automation and Live Configure mappings load unchanged, and every new feature defaults to off. With the new features off the engine output is byte-identical to 1.0 (checked across 24 random patches in all three modes).

## XY morph

The pad on the right blends four stored snapshots. Corners are A (top-left), B (top-right), C (bottom-left) and D (bottom-right).

1. Dial in a sound with the knobs and press **Store A**.
2. Change the sound, press **Store B**, and repeat for **C** and **D**.
3. Switch **Morph On**. Drag the dot, or automate / map **Macro X** and **Macro Y**: every morphable knob now follows the bilinear blend of the four corners. Knobs keep their own position and show a thin orange arc and dot at the morphed value so you can see the motion.

Morphed parameters are all continuous knobs except Mix, Input and Output (and the macros themselves). Mode, source, windows, quantizer, filter type, chord, root and every switch always follow their own controls. Store captures the *knob* values. Corners are saved with the project, with A/B slots and with presets; in a fresh preset all four corners equal the knobs. Factory presets with morph (Weather Front, Texture Atlas, Glass Tide Pools, Prism Delay, Time Folds, Ghost Chord Choir, Slow Dissolve, Pulse Engine, Sample Playground) ship four different corners.

## Sample mode

Set **Source** to *Sample* (or press **Load Sample**, or drop a file onto the display). Files are decoded on a background thread, mono files are duplicated to stereo and anything longer than 60 s is truncated. The file path is saved with the project and presets and reloaded automatically if the file still exists. Use **Position** to choose where to play, **Scan** to move through the file, and **Spray**, **Size** and **Density** to shape the cloud. MP3 decoding uses Windows' built-in decoder.

## Install (Windows)

Run `GranularMist-1.1.0-Setup.exe`; it installs `Granular Mist.vst3` to `C:\Program Files\Common Files\VST3` (administrator rights needed). Manual install: copy the whole `Granular Mist.vst3` folder there yourself.

In Live: *Preferences > Plug-ins*, switch on **Use VST3 Plug-in System Folders**, press **Rescan**, then find *Granular Mist* under Plug-ins > VST3 > OlAudio.

## Build

Windows (Visual Studio 2022 + CMake): `scripts\build-windows.bat` (or `scripts\build-windows.ps1 -Pluginval -Install`). It builds into `build-gm` at the repository root, runs the DSP tests and prints the bundle path. Then compile the installer with Inno Setup 6: `iscc installer\GranularMist.iss`.

Any platform, by hand:

```
cmake -S plugins/granular-mist -B build-gm -DCMAKE_BUILD_TYPE=Release -DMIST_BUILD_TESTS=ON
cmake --build build-gm --config Release --target GranularMist_VST3 mist_engine_test
```

`-DMIST_BUILD_SCREENSHOT=ON` adds `GranularMistScreenshot <dir>`, which renders the editor images in `docs/` (run it under `xvfb-run` on Linux).

JUCE 8.0.15 is fetched automatically; add `-DJUCE_DIR=<path>` to use a local checkout. JUCE is AGPLv3 or commercial; check the licence tier before selling. CI (`.github/workflows/granular-mist.yml`) builds on Windows and Linux, runs the DSP tests and pluginval at strictness 5, and uploads the VST3 and the Windows installer.

## Feature comparison

Described generically; Granular Mist is an independent plug-in and is not affiliated with or endorsed by any other product.

| Reference feature set | Granular Mist |
|---|---|
| Granular clouds with XY macro morph and per-grain FX | Cloud mode, 4-corner XY morph pad with Macro X/Y, per-grain filter / drive / detune / random cutoff / pitch scatter and quantizer |
| Sample-based granulator (Granulator III style) | Sample source with file load and drag and drop, scan speed, position, spray, density, window shapes, reverse probability, grain visualization with scan playhead |
| Granular reverse / pitch echo (Crystallizer style) | Echo mode: splice length, reverse, pitch per pass, recycle, tone, ping-pong, jitter, drift, harmony voice, tempo sync |
| Spectral time / blur / resonator style freeze effects | Spectral mode: spectral freeze with fade, blur, frequency shift, tilt, gate, drift and a tuned chord resonator |
| Spectral bin processing and spectral sampling | Bin FX (scramble, per-bin spectral delay with feedback, moving comb, robot, whisper, crush) and a spectral sampler with live capture or file analysis, time-stretch, loop, scatter and cross-synthesis |
| Fragment / slice sequencing | Tempo-synced fragment sequencer: 2 to 16 steps over 2 to 16 slices, six play orders, step pitch patterns, chance, gate and swing |
| Shared wet processing | Low / high cut, width, reverb with size and decay, ducking, mix, output, input gain, freeze button on every mode |
| Workflow | 62 presets, user preset files, A/B, undo/redo, resizable UI, tooltips and help line, Live Configure bank mapping |

## Known limits
- The Spectral mode reports 2048 samples of latency; Live compensates automatically.
- The spectral sampler's live capture lives in memory only (about 20 MB reserved) and is cleared when the host re-prepares the plug-in, for example after a sample-rate change.
- Tuning by ear and CPU profiling in Live are the next step.
