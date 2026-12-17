# Character

Character is an analog-style saturation plug-in for Ableton Live (product 23 in the build plan). It works as a single-band saturator in the spirit of a five-style analog box, or splits the signal into up to four bands and gives each band its own saturation style, drive, tone, feedback and movement, like a multiband distortion.

Version 1.1 (wave 2, product 52) adds a **colour unit** that sits before or after the bands, with tape machines, tube stages, console channels, a loudness inflator and a destroy section, plus seven new band styles: a hysteresis tape deck, a modelled tube preamp, an inflator curve and three fuzzes, and a destroy style. The analog models live in the shared library at [`shared/analog`](../../shared/analog), which Console Strip reuses.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel).

## Features

### Saturation styles (23)
Every band picks one style. Each style is a transfer curve plus the filtering and bias around it that gives it its character.

| Style | Character |
|---|---|
| Tape | Soft knee, treble pushed into the curve, gentle top-end loss |
| Hot Tape | Tape driven harder, more bias and head-bump weight, darker |
| Tube Clean | Mild asymmetric tube curve, light sag |
| Tube Warm | Biased tube with more even harmonics and level-dependent sag |
| Triode | Strong even harmonics, heavy sag, rounded top |
| Pentode | Harder knee, brighter, odd and even harmonics |
| Console N | Iron and transistor console, saturates the lows first |
| Console E | Bright console, mild asymmetry, airy |
| Transformer | Low-frequency iron saturation, leaves the top clean |
| Diode | Strongly asymmetric, gritty even harmonics |
| Transistor | Cubic soft clip, punchy odd harmonics |
| Fuzz | Very hard, biased, gated-feeling fuzz with the bass tamed |
| Rectify | Half-wave rectifier blend, adds an octave up |
| Foldback | Wavefolder: the wave folds back on itself as you drive harder |
| Crush | Hard clip plus bit reduction that deepens with drive |
| Smooth | Clean, symmetric soft clip |
| Tape Deck | Real magnetic hysteresis (Jiles-Atherton), with record and playback emphasis: compresses, softens transients and remembers its past |
| Preamp Tube | 12AX7 stage from the tube's own curves: grid conduction on one side, cut-off on the other, with sag |
| Inflate | The inflator curve: more density and loudness with little audible distortion |
| Germanium Fuzz | Biased two-transistor fuzz, soft on one side and hard on the other, sputters near silence |
| Muff Fuzz | Two cascaded clipping stages, very compressed and sustaining, with the top rolled off |
| Octave Fuzz | Full-wave rectified fuzz that adds an octave up |
| Destroy | Bit reduction plus sample-and-hold that drops from 48 kHz to about 1.2 kHz as you drive it |

### Colour unit (new in 1.1)
One analog unit placed **Pre** (on the input, before the bands) or **Post** (on the sum of the bands), with **Drive**, **Mix** and **Trim**. Switching units fades out, swaps and fades back in, so it doesn't click.

| Unit | What it models | Controls |
|---|---|---|
| Tape | Record pre-emphasis, Jiles-Atherton hysteresis, playback de-emphasis, head bump, gap loss, low-end loss, wow (slow wander plus drift), flutter (two faster components) and hiss. Machines: **Studio 2-Track** (clean, tight), **British 4-Track** (warm, saturates early), **Valve Master** (tube record amp in front of the tape), **Cassette Deck** (dark, wobbly, noisy) | Machine, Speed (3.75, 7.5, 15, 30 ips: moves the head bump, the top end, the emphasis and the hiss), Bias (under-bias is grittier and brighter, over-bias cleaner and darker), Wow, Flutter, Hiss |
| Tube | Koren triode equations solved against the load line (12AX7, 12AT7), grid conduction, grid blocking after big hits, power-supply sag, Miller roll-off and the coupling capacitor. Models: **12AX7 Preamp**, **12AT7 Line** (cleaner), **Two Stage** (two cascaded preamp stages), **Triode + Pentode** (parallel even and odd colour with a little air) | Tube, Bias (cold: cut-off clipping and sputter; hot: grid conduction and more even harmonics), Sag |
| Console | Input and output transformers that saturate the lows first, the amplifier stage, channel-to-channel tolerances and crosstalk. Desks: **British N** (class-A discrete, iron), **British E** (IC op-amps, slew-rate limited, bright), **American A** (discrete op-amp, punchy), **Tube Desk** | Desk, Crosstalk, Variance (left and right drift apart slightly), Noise |
| Inflator | The polynomial inflator curve with a 0 dBFS clip and an optional three-band split (240 Hz and 2.4 kHz, complementary so the bands always sum back exactly) | Effect, Curve, Clip 0 dB, Band Split |
| Destroy | Crushing compression that pumps then clips, bias-starved gating, bit reduction (continuous, 16 to 1 bit), sample-rate reduction and a darkness low-pass | Crush, Bits, Rate, Dark, Starve |

The tape unit needs 4 ms of delay for wow and flutter, so with Tape selected the plug-in reports 4 ms more latency to the host, and the dry path is delayed to match so parallel blends don't comb.

### Per band
- **Drive** (0 to 36 dB), **Tone** (tilt EQ after the curve), **Level**, **Mix** (parallel saturation for that band).
- **Feedback**: feeds the saturated signal back through a resonator at the band's centre, for a ringing, vocal emphasis.
- **Dynamics**: positive values drive loud parts harder (expanding grit); negative values drive quiet parts harder (thickens tails, tames peaks).
- **LFO**: how far the global LFO moves the band's drive (plus or minus 18 dB).
- **Stereo**: process the band in stereo, mid only or side only.
- **Mute** and **Solo**.

### Global
- **Bands**: 1 to 4, with three crossovers you can drag in the display. Crossovers are 24 dB/oct Linkwitz-Riley with allpass compensation, so the bands sum flat.
- **Input**, **Output**, **Mix** (the dry signal goes through the same allpasses, so parallel blends don't comb).
- **Punish**: adds 20 dB of drive to every band.
- **Auto Gain**: matches output loudness to input loudness as you drive harder.
- **Low Cut** before the saturation, with **Thump** (a resonant bump at the cut-off), and **High Cut** after it.
- **Oversampling**: 1x, 2x, 4x (default) or 8x, using linear-phase half-band filters. Latency is reported to the host (0, 23, 31 or 35 samples).
- **LFO**: rate in Hz or synced to the host tempo (4 bars to 1/16, triplets and dotted), five shapes (sine, triangle, saw, square, random). Synced LFOs lock to the song position.

### Display
- Live spectrum of the output with the band regions, their styles and a drive meter per band.
- Transfer curve of the selected band, updated with modulation.
- Input and output peak meters, and the current auto-gain amount.

### Presets
53 factory presets across bus, vocal, bass, drums, synth, lo-fi, mastering and style categories (including Burial Grit and Grimes Synth Crunch), plus tape, tube, console, loudness, destroy, fuzz and multiband categories for the 1.1 units (Studio Tape 15 ips, Cassette Memories, Two Stage Tube Crunch, Console E Mix Bus, Inflate Master, Crushed Drum Bus, Dying Battery, Muff Wall, Analog Multiband and more). Save and load your own presets with the Save and Load buttons; user presets are stored in your user application data folder under `OlAudio/Character/Presets` and show up in the preset menu.

## Install

**Windows:** run `Character-1.1.0-Setup.exe` from the CI artefact `Character-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `Character-1.1.0-macOS.pkg` from the CI artefact `Character-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not notarized yet, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Settings > Plug-ins > Rescan) and drop Character on an audio track, a return or the master.

## Layout

```
CMakeLists.txt
Source/Engine/Dsp.h               biquads, half-band oversampler, Linkwitz-Riley crossover
Source/Engine/Params.h            parameter table shared by the plug-in, presets and tests
Source/Engine/CharacterEngine.*   styles and the processing chain (no JUCE)
Source/Engine/ColourStage.h       colour unit: picks a model from shared/analog, pre/post, fades on switch
../../shared/analog/*             shared analog models: tape, hysteresis, tube, console, inflator, destroy, fuzz
Source/Presets.*                  factory presets
Source/PluginProcessor.*          JUCE processor, state, user presets, analyser feed
Source/UI/*                       editor, look and feel
Tests/engine_test.cpp             engine tests
Tests/Screenshot.cpp              renders the editor to PNG
installer/Character.iss           Windows installer (Inno Setup)
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Character_VST3
cmake --build build --config Release --target character_engine_test && ./build/character_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `Character_AU` too.

CI (`.github/workflows/character.yml`, which also runs when `shared/analog` changes) builds on Windows, Linux and macOS, runs the engine tests, validates the VST3 with pluginval at strictness 8 on all three, validates the AU with auval and pluginval, and produces the Windows installer and the macOS package.

## Signal flow

```
in -> oversample -> input gain -> low cut/thump -> [colour unit, Pre] -> crossover -> per band:
      [emphasis -> drive (+ punish, LFO, dynamics) -> sag/bias -> curve (+ feedback) -> de-emphasis
       -> tone -> band mix -> level] -> sum -> [colour unit, Post] -> high cut -> DC block -> auto gain
      -> mix with allpassed (and, for tape, delayed) dry -> output gain -> downsample -> out
```
